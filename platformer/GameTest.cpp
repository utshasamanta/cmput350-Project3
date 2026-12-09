#include <cmath>
#include <stdexcept>
#include <vector>

#include "AnimationSystem.h"
#include "CollisionLateSystem.h"
#include "CollisionSystem.h"
#include "ECSEngine.h"
#include "GameComponents.h"
#include "GameSystems.h"
#include "InputSystem.h"
#include "SceneSystems.h"
#include "MovementSystem.h"
#include "Staircases.h"
#include <SFML/Graphics/RenderTexture.hpp>
#include <SFML/Window/Context.hpp>

using namespace ECSEngine;

#define TEST_COMPONENTS                                                                            \
    LocationComponent, MovementComponent, CollisionComponent, SpriteComponent, SpawnComponent,     \
        CameraComponent, CameraFollower, InputComponent, GravityComponent, CameraShake,             \
        ScoreComponent, RespawnComponent, AnimationComponent, SceneComponent, Game::PlayerComponent, \
        Game::EnemyComponent, Game::ProjectileComponent, Game::CollectibleComponent,               \
        Game::GateComponent, Game::CombatZoneComponent, Game::PortalComponent,                       \
        Game::ParticleComponent, Game::SporeComponent, Game::GrabberComponent,                       \
        Game::GameSessionComponent, Game::VineComponent

class TestEngine : public EngineView<TEST_COMPONENTS>, public SceneView<TEST_COMPONENTS> {
public:
    SoundManager& GetSoundManager() override { return sounds; }
    ShaderManager& GetShaderManager() override { return shaders; }
    SpriteManager& GetSpriteManager() override { return sprites; }
    EntityManager<TEST_COMPONENTS>& GetEntityManager() override { return entities; }
    SystemManager<TEST_COMPONENTS>& GetSystemManager() override { return systems; }
    WindowManager& GetWindowManager() override { throw std::runtime_error("No test window"); }

    tSceneReturn Run(EngineView<TEST_COMPONENTS>*) override { return kSceneContinue; }

    std::shared_ptr<SceneView<TEST_COMPONENTS>> GetScene() override { return nullptr; }
    std::shared_ptr<SceneView<TEST_COMPONENTS>> MakeScene() override { return nullptr; }
    void AddScene(std::shared_ptr<SceneView<TEST_COMPONENTS>>) override {}
    void RemoveCurrentScene() override {}
    void Close() override {}

    SoundManager sounds;
    ShaderManager shaders;
    SpriteManager sprites;
    EntityManager<TEST_COMPONENTS> entities;
    SystemManager<TEST_COMPONENTS> systems;
};

void Check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void SetKey(InputComponent& input, unsigned int key, bool pressed) {
    input.lastKeydown[key] = input.keydown[key];
    input.keydown[key] = pressed;
}

int CountProjectiles(EntityManager<TEST_COMPONENTS>& entities) {
    int count = 0;
    for (const Entity& entity : entities) {
        const auto id = entity.GetID();
        if (entities.IsValid(id) && entities.HasComponent<Game::ProjectileComponent>(id)) {
            ++count;
        }
    }
    return count;
}

int CountEnemies(EntityManager<TEST_COMPONENTS>& entities) {
    int count = 0;
    for (const Entity& entity : entities) {
        const auto id = entity.GetID();
        if (entities.IsValid(id) && entities.HasComponent<Game::EnemyComponent>(id)) {
            ++count;
        }
    }
    return count;
}

void TestSceneTransitionsAndSingleAttack() {
    TestEngine engine;
    auto& entities = engine.entities;
    const auto player = entities.CreateEntity("player");
    entities.AddComponent(player, LocationComponent{{0.0f, 0.0f}});
    entities.AddComponent(player, MovementComponent{{0.0f, 0.0f}});
    entities.AddComponent(player, InputComponent{player});
    entities.AddComponent(player, SpriteComponent{1, {{0.0f, 0.0f}, 64.0f, 64.0f}, true});
    entities.AddComponent(player, Game::PlayerComponent{});
    entities.AddComponent(player, AnimationComponent{});

    const auto session = entities.CreateEntity("session");
    entities.AddComponent(session, SceneComponent{SceneMode::Playing});
    entities.AddComponent(session, Game::GameSessionComponent{player, 0, 0, 0});

    Game::GameAssets assets;
    assets.idleFrames = {3, 4, 5, 6};
    assets.attackFrames.fill(1);
    assets.projectileFrames.fill(2);
    Game::SetAnimation(entities, player, assets, Game::AnimationState::Idle, true);
    const auto& initialAnimation = entities.GetComponent<AnimationComponent>(player);
    Check(initialAnimation.frameCount == assets.idleFrames.size() &&
          initialAnimation.frames[0] == 3 && initialAnimation.frames[1] == 4 &&
          initialAnimation.frames[2] == 5 && initialAnimation.frames[3] == 6,
          "Initial idle setup should register every idle frame");
    int pauseRequests = 0;
    Game::GameSceneSystem<TEST_COMPONENTS> sceneSystem(
        [&pauseRequests](EngineView<TEST_COMPONENTS>*) { ++pauseRequests; });
    Game::GameLogicSystem<TEST_COMPONENTS> logic(assets, {});
    auto& input = entities.GetComponent<InputComponent>(player);

    SetKey(input, Key::Escape, true);
    sceneSystem.Run(&engine, &engine);
    Check(pauseRequests == 1, "Escape should request the pause scene");

    SetKey(input, Key::A, true);
    SetKey(input, Key::P, true);
    SetKey(input, Key::P, true);
    sceneSystem.Run(&engine, &engine);
    Check(pauseRequests == 1, "A held P should not request another pause scene");
    SetKey(input, Key::P, false);
    SetKey(input, Key::P, true);
    sceneSystem.Run(&engine, &engine);
    Check(pauseRequests == 2, "A fresh P press should request the pause scene");
    Check(input.keydown.none() && input.lastKeydown.none(),
          "Gameplay keys should not stay latched while the pause scene has focus");

    SetKey(input, Key::A, true);
    logic.Run(&engine, &engine);
    Check(entities.GetComponent<Game::PlayerComponent>(player).facing == -1 &&
          entities.GetComponent<SpriteComponent>(player).flipHorizontal,
          "Moving left should flip the player sprite");
    SetKey(input, Key::A, false);

    SetKey(input, Key::F, true);
    logic.Run(&engine, &engine);
    Check(!entities.GetComponent<Game::PlayerComponent>(player).attacking,
          "Attacks should be ignored before powers are unlocked");
    Check(CountProjectiles(entities) == 0,
          "No projectile should be created before powers are unlocked");

    SetKey(input, Key::F, false);
    entities.GetComponent<Game::PlayerComponent>(player).hasPowers = true;
    logic.Run(&engine, &engine);
    SetKey(input, Key::F, true);
    logic.Run(&engine, &engine);
    Check(entities.GetComponent<Game::PlayerComponent>(player).attacking,
          "A fresh F press should start the attack animation");
    Check(entities.GetComponent<Game::PlayerComponent>(player).attackCooldown == 30,
          "An attack should begin the half-second cooldown");

    entities.GetComponent<AnimationComponent>(player).currentFrame = 2;
    logic.Run(&engine, &engine);
    Check(CountProjectiles(entities) == 1,
          "The projectile should spawn once on the selected attack frame");
    for (const Entity& entity : entities) {
        const auto id = entity.GetID();
        if (!entities.IsValid(id) || !entities.HasComponent<Game::ProjectileComponent>(id)) {
            continue;
        }
        Check(entities.GetComponent<SpriteComponent>(id).flipHorizontal &&
              entities.GetComponent<MovementComponent>(id).velocity.x < 0.0f,
              "The projectile should face and travel in Eleven's direction");
        break;
    }
    logic.Run(&engine, &engine);
    Check(CountProjectiles(entities) == 1,
          "Holding F must not spawn additional projectiles");
}

void TestConfigurableEnemyHitCounts() {
    TestEngine engine;
    auto& entities = engine.entities;
    const auto player = entities.CreateEntity("player");
    entities.AddComponent(player, LocationComponent{{0.0f, 0.0f}});
    entities.AddComponent(player, MovementComponent{{0.0f, 0.0f}});
    entities.AddComponent(player, InputComponent{player});
    entities.AddComponent(player, Game::PlayerComponent{});
    entities.AddComponent(player, AnimationComponent{});
    const auto session = entities.CreateEntity("session");
    entities.AddComponent(session, SceneComponent{SceneMode::Playing});
    entities.AddComponent(session, Game::GameSessionComponent{player, 0, 0, 0});

    Game::GameAssets assets;
    assets.projectileFrames.fill(1);
    Game::GameLogicSystem<TEST_COMPONENTS> logic(assets, {});
    const auto boss = entities.CreateEntity("boss");
    entities.AddComponent(boss, LocationComponent{{500.0f, 500.0f}});
    entities.AddComponent(boss, MovementComponent{{0.0f, 0.0f}});
    entities.AddComponent(boss, SpriteComponent{1, {{0.0f, 0.0f}, 64.0f, 64.0f}, true});
    CollisionComponent collision{};
    collision.staticEntity = false;
    collision.collisionBox = {{8.0f, 8.0f}, 48.0f, 48.0f};
    entities.AddComponent(boss, collision);
    entities.AddComponent(boss, Game::EnemyComponent{10, 10, 1, -1, Game::kNoZone, 0.0f, true});

    for (int hit = 0; hit < 9; ++hit) {
        const auto projectile = entities.CreateEntity("projectile");
        entities.AddComponent(projectile, LocationComponent{{500.0f, 500.0f}});
        entities.AddComponent(projectile, SpriteComponent{1, {{0.0f, 0.0f}, 40.0f, 40.0f}, true});
        entities.AddComponent(projectile, Game::ProjectileComponent{1, 1, 90});
        logic.Run(&engine, &engine);
        Check(entities.IsValid(boss), "The boss should survive fewer than ten hits");
    }
    Check(entities.GetComponent<Game::EnemyComponent>(boss).health == 1,
          "The boss hit-point value should be configurable");

    const auto lastProjectile = entities.CreateEntity("projectile");
    entities.AddComponent(lastProjectile, LocationComponent{{500.0f, 500.0f}});
    entities.AddComponent(lastProjectile, SpriteComponent{1, {{0.0f, 0.0f}, 40.0f, 40.0f}, true});
    entities.AddComponent(lastProjectile, Game::ProjectileComponent{1, 1, 90});
    logic.Run(&engine, &engine);
    Check(entities.GetComponent<Game::EnemyComponent>(boss).dead,
          "The tenth hit should defeat the boss");
    for (int frame = 0; frame < 30; ++frame) {
        logic.Run(&engine, &engine);
    }
    Check(!entities.IsValid(boss), "A defeated boss should be removed after its effect window");

    const auto normal = entities.CreateEntity("normal-enemy");
    entities.AddComponent(normal, LocationComponent{{300.0f, 300.0f}});
    entities.AddComponent(normal, MovementComponent{{0.0f, 0.0f}});
    entities.AddComponent(normal, SpriteComponent{1, {{0.0f, 0.0f}, 64.0f, 64.0f}, true});
    entities.AddComponent(normal, collision);
    entities.AddComponent(
        normal, Game::EnemyComponent{2, 2, 1, -1, Game::kNoZone, 0.0f, false});
    for (int hit = 0; hit < 2; ++hit) {
        const auto projectile = entities.CreateEntity("projectile");
        entities.AddComponent(projectile, LocationComponent{{300.0f, 300.0f}});
        entities.AddComponent(projectile,
                              SpriteComponent{1, {{0.0f, 0.0f}, 40.0f, 40.0f}, true});
        entities.AddComponent(projectile, Game::ProjectileComponent{1, 1, 90});
        logic.Run(&engine, &engine);
    }
    Check(entities.GetComponent<Game::EnemyComponent>(normal).dead,
          "Two hits should defeat a normal enemy");
    for (int frame = 0; frame < 30; ++frame) {
        logic.Run(&engine, &engine);
    }
    Check(!entities.IsValid(normal),
          "A defeated normal enemy should be removed after its death animation");
}

void TestProjectilesStopAtWalls() {
    TestEngine engine;
    auto& entities = engine.entities;
    const auto player = entities.CreateEntity("player");
    entities.AddComponent(player, LocationComponent{{0.0f, 0.0f}});
    entities.AddComponent(player, MovementComponent{{0.0f, 0.0f}});
    entities.AddComponent(player, InputComponent{player});
    entities.AddComponent(player, Game::PlayerComponent{});
    entities.AddComponent(player, AnimationComponent{});

    const auto session = entities.CreateEntity("session");
    entities.AddComponent(session, SceneComponent{SceneMode::Playing});
    entities.AddComponent(session, Game::GameSessionComponent{player, 0, 0, 0});

    const auto wall = entities.CreateEntity("wall");
    entities.AddComponent(wall, LocationComponent{{100.0f, 100.0f}});
    CollisionComponent wallCollision{};
    wallCollision.staticEntity = true;
    wallCollision.collisionBox = {{0.0f, 0.0f}, 64.0f, 64.0f};
    entities.AddComponent(wall, wallCollision);

    const auto projectile = entities.CreateEntity("projectile");
    entities.AddComponent(projectile, LocationComponent{{110.0f, 110.0f}});
    entities.AddComponent(
        projectile, SpriteComponent{1, {{0.0f, 0.0f}, 40.0f, 40.0f}, true});
    entities.AddComponent(projectile, Game::ProjectileComponent{1, 1, 90});

    Game::GameLogicSystem<TEST_COMPONENTS> logic(Game::GameAssets{}, {});
    logic.Run(&engine, &engine);
    Check(!entities.IsValid(projectile),
          "A telekinetic projectile should be destroyed by a solid wall");
}

void TestOneWayPlatformsAndDropThrough() {
    TestEngine engine;
    auto& entities = engine.entities;
    const auto session = entities.CreateEntity("session");
    entities.AddComponent(session, SceneComponent{SceneMode::Playing});

    const auto platform = entities.CreateEntity("floating-platform");
    entities.AddComponent(platform, LocationComponent{{0.0f, 100.0f}});
    CollisionComponent platformCollision{};
    platformCollision.staticEntity = true;
    platformCollision.oneWay = true;
    platformCollision.collisionBox = {{0.0f, 0.0f}, 200.0f, 8.0f};
    entities.AddComponent(platform, platformCollision);

    const auto dropping = entities.CreateEntity("dropping-player");
    entities.AddComponent(dropping, LocationComponent{{10.0f, 90.0f}});
    entities.AddComponent(dropping, MovementComponent{{0.0f, 3.0f}});
    CollisionComponent droppingCollision{};
    droppingCollision.collisionBox = {{0.0f, 0.0f}, 20.0f, 20.0f};
    droppingCollision.previousCollisionBox = {{10.0f, 80.0f}, 20.0f, 20.0f};
    droppingCollision.onGround = true;
    entities.AddComponent(dropping, droppingCollision);
    entities.AddComponent(dropping, InputComponent{dropping});
    entities.GetComponent<InputComponent>(dropping).keydown[Key::Down] = true;

    const auto ascending = entities.CreateEntity("ascending-body");
    entities.AddComponent(ascending, LocationComponent{{40.0f, 90.0f}});
    entities.AddComponent(ascending, MovementComponent{{0.0f, -5.0f}});
    CollisionComponent ascendingCollision{};
    ascendingCollision.collisionBox = {{0.0f, 0.0f}, 20.0f, 20.0f};
    ascendingCollision.previousCollisionBox = {{40.0f, 110.0f}, 20.0f, 20.0f};
    entities.AddComponent(ascending, ascendingCollision);

    const auto landing = entities.CreateEntity("landing-body");
    entities.AddComponent(landing, LocationComponent{{70.0f, 90.0f}});
    entities.AddComponent(landing, MovementComponent{{0.0f, 5.0f}});
    CollisionComponent landingCollision{};
    landingCollision.collisionBox = {{0.0f, 0.0f}, 20.0f, 20.0f};
    landingCollision.previousCollisionBox = {{70.0f, 70.0f}, 20.0f, 20.0f};
    entities.AddComponent(landing, landingCollision);

    InputSystem<TEST_COMPONENTS> inputSystem;
    inputSystem.Run(&engine, &engine);
    Check(entities.GetComponent<InputComponent>(dropping).dropThroughFrames > 0,
          "Pressing Down while grounded should enable a brief drop-through");

    CollisionSystem<TEST_COMPONENTS> collisionSystem;
    collisionSystem.Run(&engine, &engine);
    Check(entities.GetComponent<LocationComponent>(dropping).loc.y == 90.0f,
          "Down should let the player pass through a one-way platform");
    Check(entities.GetComponent<LocationComponent>(ascending).loc.y == 90.0f,
          "One-way platforms should not block upward jumps from below");
    Check(entities.GetComponent<LocationComponent>(landing).loc.y == 80.0f &&
              entities.GetComponent<CollisionComponent>(landing).onGround,
          "One-way platforms should support the player when landing from above");
}

void TestDashAvoidsContactDamage() {
    TestEngine engine;
    auto& entities = engine.entities;
    const auto player = entities.CreateEntity("player");
    entities.AddComponent(player, LocationComponent{{0.0f, 0.0f}});
    entities.AddComponent(player, MovementComponent{{0.0f, 0.0f}});
    entities.AddComponent(player, InputComponent{player});
    entities.AddComponent(player, Game::PlayerComponent{});
    entities.AddComponent(player, AnimationComponent{});
    CollisionComponent playerCollision{};
    playerCollision.collisionBox = {{0.0f, 0.0f}, 32.0f, 32.0f};
    entities.AddComponent(player, playerCollision);

    const auto enemy = entities.CreateEntity("enemy");
    entities.AddComponent(enemy, LocationComponent{{0.0f, 0.0f}});
    entities.AddComponent(enemy, MovementComponent{{0.0f, 0.0f}});
    CollisionComponent enemyCollision{};
    enemyCollision.collisionBox = {{0.0f, 0.0f}, 32.0f, 32.0f};
    entities.AddComponent(enemy, enemyCollision);
    entities.AddComponent(enemy, Game::EnemyComponent{});

    const auto session = entities.CreateEntity("session");
    entities.AddComponent(session, SceneComponent{SceneMode::Playing});
    entities.AddComponent(session, Game::GameSessionComponent{player, 0, 0, 0});

    Game::GameAssets assets;
    Game::GameLogicSystem<TEST_COMPONENTS> logic(assets, {});
    auto& input = entities.GetComponent<InputComponent>(player);
    input.lastDash = kDashIntervalFrames - kDashDurationFrames + 1;
    logic.Run(&engine, &engine);
    Check(entities.GetComponent<Game::PlayerComponent>(player).health == 5,
          "An active dash should prevent enemy contact damage");

    input.lastDash = kDashIntervalFrames - kDashDurationFrames;
    logic.Run(&engine, &engine);
    Check(entities.GetComponent<Game::PlayerComponent>(player).health == 4,
          "Enemy contact should damage the player after the dash ends");
}

void TestVecnaChasesAndHitsHarder() {
    TestEngine engine;
    auto& entities = engine.entities;
    const auto player = entities.CreateEntity("player");
    entities.AddComponent(player, LocationComponent{{0.0f, 0.0f}});
    entities.AddComponent(player, MovementComponent{{0.0f, 0.0f}});
    entities.AddComponent(player, InputComponent{player});
    entities.AddComponent(player, Game::PlayerComponent{});
    entities.AddComponent(player, AnimationComponent{});
    CollisionComponent playerCollision{};
    playerCollision.collisionBox = {{0.0f, 0.0f}, 32.0f, 32.0f};
    entities.AddComponent(player, playerCollision);

    const auto session = entities.CreateEntity("session");
    entities.AddComponent(session, SceneComponent{SceneMode::Playing});
    entities.AddComponent(session, Game::GameSessionComponent{player, 0, 0, 0});

    Game::GameAssets assets;
    Game::GameBalance balance;
    Game::GameLogicSystem<TEST_COMPONENTS> logic(assets, balance);
    const auto boss = Game::CreateEnemy(
        entities, assets, balance, {700.0f, 0.0f}, 2, Game::kNoZone, true);

    logic.Run(&engine, &engine);
    Check(entities.GetComponent<MovementComponent>(boss).velocity.x == -balance.bossSpeed,
          "Vecna should chase Eleven from farther away and faster than a Demogorgon");

    entities.GetComponent<LocationComponent>(boss).loc = {0.0f, 0.0f};
    logic.Run(&engine, &engine);
    Check(entities.GetComponent<Game::PlayerComponent>(player).health ==
              5 - balance.bossContactDamage,
          "Vecna should deal his configured contact damage");
}

void TestVecnaSettlesBelowPlatform() {
    TestEngine engine;
    auto& entities = engine.entities;
    const auto player = entities.CreateEntity("player");
    entities.AddComponent(player, LocationComponent{{3040.0f, 328.0f}});
    entities.AddComponent(player, MovementComponent{});
    entities.AddComponent(player, InputComponent{player});
    entities.AddComponent(player, Game::PlayerComponent{});
    entities.AddComponent(player, AnimationComponent{});
    CollisionComponent playerCollision{};
    playerCollision.collisionBox = {{40.0f, 25.0f}, 48.0f, 95.0f};
    entities.AddComponent(player, playerCollision);

    const auto session = entities.CreateEntity("session");
    entities.AddComponent(session, SceneComponent{SceneMode::Playing});
    entities.AddComponent(session, Game::GameSessionComponent{player, 0, 0, 0});

    Game::GameAssets assets;
    Game::GameBalance balance;
    Game::GameLogicSystem<TEST_COMPONENTS> logic(assets, balance);
    MovementSystem<TEST_COMPONENTS> movement;
    AnimationSystem<TEST_COMPONENTS> animation;
    const auto boss = Game::CreateEnemy(
        entities, assets, balance, {3001.5f, 446.0f}, 2, Game::kNoZone, true);

    logic.Run(&engine, &engine);
    Check(entities.GetComponent<MovementComponent>(boss).velocity.x == -1.5f,
          "Vecna should slow down as his center lines up with Eleven's");
    for (int frame = 0; frame < 120; ++frame) {
        movement.Run(&engine, &engine);
        animation.Run(&engine, &engine);
        logic.Run(&engine, &engine);
        Check(entities.GetComponent<LocationComponent>(boss).loc.x == 3000.0f &&
                  entities.GetComponent<SpriteComponent>(boss).flipHorizontal,
              "Vecna should settle in place and keep facing left under the platform");
        Check(!entities.GetComponent<Game::EnemyComponent>(boss).attacking,
              "Vecna should not swing when Eleven is above his reach");
    }

    entities.GetComponent<LocationComponent>(player).loc.y = 520.0f;
    logic.Run(&engine, &engine);
    Check(entities.GetComponent<Game::EnemyComponent>(boss).attacking,
          "Vecna should swing when Eleven returns to his height");
}

// AI-assisted: exercise the fall check after movement, before the camera runs.
void TestFallRespawnsPlayerAndCamera() {
    TestEngine engine;
    auto& entities = engine.entities;
    const auto player = entities.CreateEntity("player");
    entities.AddComponent(player, LocationComponent{{-140.0f, 895.0f}});
    entities.AddComponent(player, MovementComponent{{-8.0f, 30.0f}});
    entities.AddComponent(player, RespawnComponent{{700.0f, 520.0f}});
    entities.AddComponent(player, InputComponent{player});
    entities.AddComponent(player, AnimationComponent{});
    CollisionComponent collision{};
    collision.collisionBox = {{40.0f, 25.0f}, 48.0f, 95.0f};
    collision.previousCollisionBox = {{-100.0f, 920.0f}, 48.0f, 95.0f};
    entities.AddComponent(player, collision);
    Game::PlayerComponent playerData;
    playerData.hasPowers = true;
    playerData.health = 3;
    entities.AddComponent(player, playerData);

    const auto camera = entities.CreateEntity("camera");
    CameraComponent cameraData{};
    cameraData.position = {-200.0f, 640.0f};
    entities.AddComponent(camera, cameraData);

    const auto session = entities.CreateEntity("session");
    entities.AddComponent(session, SceneComponent{SceneMode::Playing});
    Game::GameSessionComponent sessionData;
    sessionData.player = player;
    sessionData.compassCollected = true;
    sessionData.fallRespawnY = 896.0f;
    sessionData.camera = camera;
    sessionData.cameraStart = {764.0f, 640.0f};
    entities.AddComponent(session, sessionData);

    Game::GameLogicSystem<TEST_COMPONENTS> logic({}, {});
    logic.Run(&engine, &engine);
    Check(entities.GetComponent<LocationComponent>(player).loc.y == 895.0f,
          "Leaving the left edge should only respawn Eleven after she falls below the map");

    entities.AddComponent(camera, CameraShake{5, {4.0f, 2.0f}});
    entities.GetComponent<InputComponent>(player).wallJumpFrames = 4;
    MovementSystem<TEST_COMPONENTS> movement;
    movement.Run(&engine, &engine);
    logic.Run(&engine, &engine);

    const auto position = entities.GetComponent<LocationComponent>(player).loc;
    const auto velocity = entities.GetComponent<MovementComponent>(player).velocity;
    const auto previousBox = entities.GetComponent<CollisionComponent>(player).previousCollisionBox;
    Check(position.x == 700.0f && position.y == 520.0f && velocity.x == 0.0f && velocity.y == 0.0f,
          "A fall should respawn Eleven at rest at the original spawn point");
    Check(previousBox.topLeft.x == 740.0f && previousBox.topLeft.y == 545.0f &&
              entities.GetComponent<InputComponent>(player).wallJumpFrames == 0,
          "Respawning should reset the previous hitbox and clear the wall jump state");
    const auto cameraCenter = entities.GetComponent<CameraComponent>(camera).position;
    Check(cameraCenter.x == 764.0f && cameraCenter.y == 640.0f &&
              entities.GetComponent<CameraShake>(camera).frameLimit == 0,
          "A fall should reset the camera and clear any shake on the respawn frame");
    const auto& playerAfterFall = entities.GetComponent<Game::PlayerComponent>(player);
    Check(playerAfterFall.hasPowers && playerAfterFall.health == 3 &&
              entities.GetComponent<Game::GameSessionComponent>(session).compassCollected,
          "A fall should preserve existing health, powers, and collectibles");
}

// AI-assisted: start each kind of fight while Eleven is on a one-way platform.
void TestEnemiesSpawnOnSolidGround() {
    constexpr float floorY = 640.0f;
    for (const bool bossZone : {false, true}) {
        TestEngine engine;
        auto& entities = engine.entities;
        const auto player = entities.CreateEntity("player");
        entities.AddComponent(player, LocationComponent{{180.0f, 328.0f}});
        entities.AddComponent(player, MovementComponent{});
        entities.AddComponent(player, InputComponent{player});
        entities.AddComponent(player, Game::PlayerComponent{1, 5, 0, 0, 0, true});
        entities.AddComponent(player, AnimationComponent{});
        CollisionComponent playerCollision{};
        playerCollision.collisionBox = {{40.0f, 25.0f}, 48.0f, 95.0f};
        entities.AddComponent(player, playerCollision);

        const auto floor = entities.CreateEntity("floor");
        entities.AddComponent(floor, LocationComponent{{0.0f, floorY}});
        CollisionComponent floorCollision{};
        floorCollision.staticEntity = true;
        floorCollision.collisionBox = {{0.0f, 0.0f}, 700.0f, 64.0f};
        entities.AddComponent(floor, floorCollision);

        const auto platform = entities.CreateEntity("platform");
        entities.AddComponent(platform, LocationComponent{{200.0f, 448.0f}});
        CollisionComponent platformCollision = floorCollision;
        platformCollision.oneWay = true;
        platformCollision.collisionBox = {{0.0f, 0.0f}, 192.0f, 8.0f};
        entities.AddComponent(platform, platformCollision);

        const auto leftGate = entities.CreateEntity("left-gate");
        const auto rightGate = entities.CreateEntity("right-gate");
        for (const auto gate : {leftGate, rightGate}) {
            entities.AddComponent(gate, SpriteComponent{});
            entities.AddComponent(gate, Game::GateComponent{});
        }
        const auto zone = entities.CreateEntity("combat-zone");
        entities.AddComponent(zone, Game::CombatZoneComponent{
            100.0f, 600.0f, leftGate, rightGate, 2, 0, false, false, bossZone,
            0, 0, bossZone ? 1 : 3, 1});
        const auto session = entities.CreateEntity("session");
        entities.AddComponent(session, SceneComponent{SceneMode::Playing});
        Game::GameSessionComponent sessionData{};
        sessionData.player = player;
        sessionData.powerSnack = EntityManager<TEST_COMPONENTS>::kNullComponent;
        entities.AddComponent(session, sessionData);

        Game::GameLogicSystem<TEST_COMPONENTS> logic({}, {});
        logic.Run(&engine, &engine);

        int enemyCount = 0;
        for (const auto& entity : entities) {
            const auto id = entity.GetID();
            if (!entities.HasComponent<Game::EnemyComponent>(id)) {
                continue;
            }
            ++enemyCount;
            const auto enemyBox = Game::GetWorldBox(entities, id);
            Check(enemyBox.topLeft.y + enemyBox.height == floorY,
                  "Enemies should spawn on solid ground below the platform");
            const auto position = entities.GetComponent<LocationComponent>(id).loc;
            const auto& sprite = entities.GetComponent<SpriteComponent>(id);
            const float plantedFeet = bossZone ? 181.0f / 192.0f : 578.0f / 724.0f;
            const float visibleFeetY = position.y + sprite.bounds.topLeft.y +
                                       sprite.bounds.height * plantedFeet;
            Check(std::abs(visibleFeetY - floorY) < 1.0f,
                  "A planted frame should render the enemy's feet at the floor");
        }
        Check(enemyCount == (bossZone ? 1 : 3), "The expected enemy wave should spawn");
    }
}

void TestGrabberRespawnsPlayer() {
    TestEngine engine;
    auto& entities = engine.entities;

    const auto player = entities.CreateEntity("player");
    entities.AddComponent(player, LocationComponent{{100.0f, 100.0f}});
    entities.AddComponent(player, MovementComponent{{3.0f, 4.0f}});
    entities.AddComponent(player, RespawnComponent{{700.0f, 520.0f}});
    entities.AddComponent(player, InputComponent{player});
    entities.AddComponent(player, AnimationComponent{});
    entities.AddComponent(player, Game::PlayerComponent{});
    CollisionComponent playerCollision{};
    playerCollision.collisionBox = {{0.0f, 0.0f}, 48.0f, 95.0f};
    entities.AddComponent(player, playerCollision);

    const auto grabber = entities.CreateEntity("grabber");
    entities.AddComponent(grabber, LocationComponent{{92.0f, 100.0f}});
    entities.AddComponent(
        grabber, Game::GrabberComponent{100.0f, 220.0f, 0.0f, 1, 0});

    const auto session = entities.CreateEntity("session");
    entities.AddComponent(session, SceneComponent{SceneMode::Playing});
    Game::GameSessionComponent sessionData{};
    sessionData.player = player;
    entities.AddComponent(session, sessionData);

    Game::GameLogicSystem<TEST_COMPONENTS> logic({}, {});
    for (int frame = 0; frame < 13; ++frame) {
        logic.Run(&engine, &engine);
    }

    const auto position = entities.GetComponent<LocationComponent>(player).loc;
    const auto velocity = entities.GetComponent<MovementComponent>(player).velocity;
    Check(position.x == 700.0f && position.y == 520.0f &&
              velocity.x == 0.0f && velocity.y == 0.0f,
          "Touching a grabber should respawn the player at rest");
}

void TestEnemiesSpawnBetweenCombatGates() {
    TestEngine engine;
    auto& entities = engine.entities;
    const auto player = entities.CreateEntity("player");
    entities.AddComponent(player, LocationComponent{{150.0f, 520.0f}});
    entities.AddComponent(player, MovementComponent{{0.0f, 0.0f}});
    entities.AddComponent(player, InputComponent{player});
    entities.AddComponent(player, Game::PlayerComponent{1, 5, 0, 0, 0, true});
    entities.AddComponent(player, AnimationComponent{});
    CollisionComponent playerCollision{};
    playerCollision.collisionBox = {{40.0f, 25.0f}, 48.0f, 95.0f};
    entities.AddComponent(player, playerCollision);

    constexpr float zoneStart = 100.0f;
    constexpr float zoneEnd = 600.0f;
    const auto leftGate = entities.CreateEntity("left-gate");
    const auto rightGate = entities.CreateEntity("right-gate");
    entities.AddComponent(leftGate, LocationComponent{{zoneStart - 32.0f, 576.0f}});
    entities.AddComponent(rightGate, LocationComponent{{zoneEnd - 32.0f, 576.0f}});
    for (const auto gate : {leftGate, rightGate}) {
        entities.AddComponent(gate, SpriteComponent{});
        entities.AddComponent(gate, Game::GateComponent{});
    }

    const auto zone = entities.CreateEntity("combat-zone");
    entities.AddComponent(zone, Game::CombatZoneComponent{
        zoneStart, zoneEnd, leftGate, rightGate, 0, 0, false, false, false,
        0, 0, 3, 3});
    const auto session = entities.CreateEntity("session");
    entities.AddComponent(session, SceneComponent{SceneMode::Playing});
    Game::GameSessionComponent sessionData{};
    sessionData.player = player;
    sessionData.powerSnack = EntityManager<TEST_COMPONENTS>::kNullComponent;
    entities.AddComponent(session, sessionData);

    Game::GameLogicSystem<TEST_COMPONENTS> logic(Game::GameAssets{}, {});
    logic.Run(&engine, &engine);

    Check(entities.HasComponent<CollisionComponent>(leftGate) &&
              entities.HasComponent<CollisionComponent>(rightGate),
          "An active combat section should lock both gates");

    int enemyCount = 0;
    for (const auto& entity : entities) {
        const auto id = entity.GetID();
        if (!entities.IsValid(id) || !entities.HasComponent<Game::EnemyComponent>(id)) {
            continue;
        }
        ++enemyCount;
        const auto enemyBox = Game::GetWorldBox(entities, id);
        Check(enemyBox.topLeft.x >= zoneStart &&
                  enemyBox.topLeft.x + enemyBox.width <= zoneEnd,
              "Enemies must remain inside the gates so projectiles can reach them");
    }
    Check(enemyCount == 3, "A standard combat wave should spawn three enemies");
    const auto& initialZone = entities.GetComponent<Game::CombatZoneComponent>(zone);
    Check(initialZone.currentWave == 1 && initialZone.totalWaves == 3,
          "A standard combat zone should begin its three-wave encounter");

    for (int wave = 1; wave <= 3; ++wave) {
        std::vector<EntityID> livingEnemies;
        for (const Entity& entity : entities) {
            const auto id = entity.GetID();
            if (entities.IsValid(id) && entities.HasComponent<Game::EnemyComponent>(id) &&
                !entities.GetComponent<Game::EnemyComponent>(id).dead) {
                livingEnemies.push_back(id);
            }
        }
        Check(livingEnemies.size() == 3,
              "Each standard wave should contain three active enemies");
        for (const auto enemy : livingEnemies) {
            const auto enemyBox = Game::GetWorldBox(entities, enemy);
            const int hitsNeeded = entities.GetComponent<Game::EnemyComponent>(enemy).health;
            for (int hit = 0; hit < hitsNeeded; ++hit) {
                const auto projectile = entities.CreateEntity("test-projectile");
                entities.AddComponent(projectile, LocationComponent{enemyBox.topLeft});
                entities.AddComponent(
                    projectile, SpriteComponent{1, {{0.0f, 0.0f}, 40.0f, 40.0f}, true});
                entities.AddComponent(
                    projectile, Game::ProjectileComponent{1, 1, 90});
            }
        }
        logic.Run(&engine, &engine);
        logic.Run(&engine, &engine);
        const auto& currentZone =
            entities.GetComponent<Game::CombatZoneComponent>(zone);
        if (wave < 3) {
            Check(currentZone.currentWave == wave + 1 &&
                      currentZone.remainingEnemies == 3 && !currentZone.cleared,
                  "Defeating a wave should spawn the next wave before clearing the zone");
        } else {
            Check(currentZone.cleared,
                  "A standard combat zone should clear only after its final wave");
        }
    }
}

void TestSectionActivatesBeforePowerPickup() {
    TestEngine engine;
    auto& entities = engine.entities;
    const auto player = entities.CreateEntity("player");
    entities.AddComponent(player, LocationComponent{{100.0f, 0.0f}});
    entities.AddComponent(player, MovementComponent{{0.0f, 0.0f}});
    entities.AddComponent(player, InputComponent{player});
    entities.AddComponent(player, Game::PlayerComponent{});
    entities.AddComponent(player, AnimationComponent{});
    CollisionComponent playerCollision{};
    playerCollision.collisionBox = {{0.0f, 0.0f}, 32.0f, 32.0f};
    entities.AddComponent(player, playerCollision);

    const auto leftGate = entities.CreateEntity("left-gate");
    const auto rightGate = entities.CreateEntity("right-gate");
    for (const auto gate : {leftGate, rightGate}) {
        entities.AddComponent(gate, LocationComponent{{0.0f, 0.0f}});
        entities.AddComponent(
            gate, SpriteComponent{1, {{0.0f, 0.0f}, 32.0f, 64.0f}, true});
        entities.AddComponent(gate, Game::GateComponent{});
    }
    const auto zone = entities.CreateEntity("zone");
    entities.AddComponent(zone, Game::CombatZoneComponent{
                                    50.0f, 150.0f, leftGate, rightGate, 0, 0, false, false, false});

    const auto powerCore = entities.CreateEntity("eggo-box");
    entities.AddComponent(powerCore, LocationComponent{{1000.0f, 0.0f}});
    entities.AddComponent(
        powerCore, SpriteComponent{1, {{0.0f, 0.0f}, 64.0f, 64.0f}, true});
    entities.AddComponent(powerCore, Game::CollectibleComponent{
        Game::CollectibleKind::PowerCore, 0.0f, 0.0f});

    const auto session = entities.CreateEntity("session");
    entities.AddComponent(session, SceneComponent{SceneMode::Playing});
    Game::GameSessionComponent sessionData{};
    sessionData.player = player;
    sessionData.powerSnack = powerCore;
    entities.AddComponent(session, sessionData);

    Game::GameLogicSystem<TEST_COMPONENTS> logic(Game::GameAssets{}, {});
    logic.Run(&engine, &engine);
    Check(CountEnemies(entities) == 3,
          "Entering section two should spawn enemies before the power pickup");
    Check(entities.GetComponent<Game::CombatZoneComponent>(zone).activated,
          "Section two should lock when the powerless player enters");
    Check(!entities.GetComponent<Game::PlayerComponent>(player).hasPowers,
          "Entering combat must not grant powers before collecting the Eggo");
}

void TestCollectiblesAndStoryGatedPortal() {
    TestEngine engine;
    engine.sounds.RegisterSound("assets/nearportal.ogg", "nearportal");
    auto& entities = engine.entities;
    const auto player = entities.CreateEntity("player");
    entities.AddComponent(player, LocationComponent{{0.0f, 0.0f}});
    entities.AddComponent(player, MovementComponent{{0.0f, 0.0f}});
    entities.AddComponent(player, InputComponent{player});
    CollisionComponent playerCollision{};
    playerCollision.collisionBox = {{0.0f, 0.0f}, 32.0f, 32.0f};
    entities.AddComponent(player, playerCollision);
    entities.AddComponent(player, Game::PlayerComponent{1, 4});
    entities.AddComponent(player, AnimationComponent{});

    const auto portal = entities.CreateEntity("portal");
    entities.AddComponent(portal, LocationComponent{{500.0f, 0.0f}});
    entities.AddComponent(portal, SpriteComponent{1, {{0.0f, 0.0f}, 32.0f, 64.0f}, true});
    entities.AddComponent(portal, AnimationComponent{});
    entities.AddComponent(portal, Game::PortalComponent{});

    const auto power = entities.CreateEntity("power");
    const auto walkie = entities.CreateEntity("walkie");
    const auto firstAid = entities.CreateEntity("first-aid");
    const auto extraAid = entities.CreateEntity("extra-aid");
    const auto compass = entities.CreateEntity("compass");
    const auto portalKey = entities.CreateEntity("portal-key");
    for (const auto collectible : {power, walkie, firstAid, extraAid, compass, portalKey}) {
        entities.AddComponent(collectible, LocationComponent{{0.0f, 0.0f}});
        entities.AddComponent(
            collectible, SpriteComponent{1, {{0.0f, 0.0f}, 64.0f, 64.0f}, true});
    }
    entities.AddComponent(power, Game::CollectibleComponent{
        Game::CollectibleKind::PowerCore, 0.0f, 0.0f});
    entities.AddComponent(walkie, Game::CollectibleComponent{
        Game::CollectibleKind::WalkieTalkie, 0.0f, 0.0f});
    entities.AddComponent(firstAid, Game::CollectibleComponent{
        Game::CollectibleKind::FirstAid, 0.0f, 0.0f});
    entities.AddComponent(extraAid, Game::CollectibleComponent{
        Game::CollectibleKind::FirstAid, 0.0f, 0.0f});
    entities.AddComponent(compass, Game::CollectibleComponent{
        Game::CollectibleKind::Compass, 0.0f, 0.0f});
    entities.AddComponent(portalKey, Game::CollectibleComponent{
        Game::CollectibleKind::PortalWalkieTalkie, 0.0f, 0.0f});

    const auto regularZone = entities.CreateEntity("regular-zone");
    const auto bossZone = entities.CreateEntity("boss-zone");
    entities.AddComponent(regularZone, Game::CombatZoneComponent{
        100.0f, 150.0f, 0, 0, 0, 0, true, true, false});
    entities.AddComponent(bossZone, Game::CombatZoneComponent{
        200.0f, 250.0f, 0, 0, 1, 0, true, true, true});

    const auto session = entities.CreateEntity("session");
    entities.AddComponent(session, SceneComponent{SceneMode::Playing});
    Game::GameSessionComponent sessionData{};
    sessionData.player = player;
    sessionData.powerSnack = power;
    sessionData.portal = portal;
    entities.AddComponent(session, sessionData);

    Game::GameLogicSystem<TEST_COMPONENTS> logic(Game::GameAssets{}, {});
    logic.Run(&engine, &engine);

    const auto& playerState = entities.GetComponent<Game::PlayerComponent>(player);
    Check(playerState.hasPowers, "Walking into Eggos should unlock telekinetic powers");
    Check(entities.GetComponent<Game::GameSessionComponent>(session).communicationEstablished,
          "Picking up the walkie-talkie should establish communication");
    Check(entities.GetComponent<Game::GameSessionComponent>(session).compassCollected,
          "Picking up the compass should record the optional collectible");
    Check(entities.GetComponent<Game::GameSessionComponent>(session).walkieCollected,
          "Picking up the boss key should unlock the portal");
    Check(playerState.health == 5,
          "A first-aid kit should restore one health point without exceeding the maximum");
    Check(entities.IsValid(extraAid),
          "A first-aid kit should remain when health is already at maximum");
    Check(entities.GetComponent<Game::PortalComponent>(portal).active,
          "The portal should activate only after all zones and story objectives are complete");
}

void TestLoopingAndOneShotAnimations() {
    TestEngine engine;
    const auto entity = engine.entities.CreateEntity("animated");
    AnimationComponent animation;
    animation.frames = {1, 2, 3, 4, 5, 6};
    animation.frameCount = 2;
    animation.ticksPerFrame = 1;
    engine.entities.AddComponent(entity, animation);

    AnimationSystem<TEST_COMPONENTS> system;
    system.Run(&engine, &engine);
    Check(engine.entities.GetComponent<AnimationComponent>(entity).currentFrame == 1,
          "Animation should advance to the next frame");
    system.Run(&engine, &engine);
    Check(engine.entities.GetComponent<AnimationComponent>(entity).currentFrame == 0,
          "Looping animation should wrap to its first frame");

    auto& oneShot = engine.entities.GetComponent<AnimationComponent>(entity);
    oneShot.currentFrame = 0;
    oneShot.loop = false;
    oneShot.playing = true;
    oneShot.finished = false;
    system.Run(&engine, &engine);
    system.Run(&engine, &engine);
    Check(oneShot.finished && !oneShot.playing && oneShot.currentFrame == 1,
          "Non-looping animation should stop on its final frame");
}

// AI-assisted: use the actual movement and collision systems for every required jump.
void TestStaircaseJumps() {
    for (const auto& stairs : Game::kStaircases) {
        TestEngine engine;
        auto& entities = engine.entities;
        Game::CreateStaircase(entities, {}, {}, stairs);
        const auto floor = entities.CreateEntity("floor");
        entities.AddComponent(floor, LocationComponent{{0.0f, Game::kStairFloor}});
        CollisionComponent solid{};
        solid.staticEntity = true;
        solid.collisionBox = {{0.0f, 0.0f}, 6144.0f, 64.0f};
        entities.AddComponent(floor, solid);

        const auto player = entities.CreateEntity("jumper");
        entities.AddComponent(player, LocationComponent{});
        entities.AddComponent(player, MovementComponent{});
        entities.AddComponent(player, InputComponent{player});
        entities.AddComponent(player, GravityComponent{{0.0f, 1.0f}});
        CollisionComponent body{};
        body.collisionBox = {{40.0f, 25.0f}, 48.0f, 95.0f};
        body.onGround = true;
        entities.AddComponent(player, body);
        engine.sounds.RegisterSound("assets/sfx_jump-high.ogg", "jumpLong");

        CollisionLateSystem<TEST_COMPONENTS> previousBoxes;
        InputSystem<TEST_COMPONENTS> input;
        GravitySystem<TEST_COMPONENTS> gravity;
        MovementSystem<TEST_COMPONENTS> movement;
        CollisionSystem<TEST_COMPONENTS> collision;
        const auto jump = [&](float edgeX, float takeoffY, float targetX, float targetY) {
            auto& keys = entities.GetComponent<InputComponent>(player);
            keys = InputComponent{player};
            keys.keydown[Key::Right] = true;
            keys.keydown[Key::Space] = true;
            entities.GetComponent<LocationComponent>(player).loc = {edgeX - 90.0f, takeoffY - 120.0f};
            entities.GetComponent<MovementComponent>(player).velocity = {};
            entities.GetComponent<CollisionComponent>(player) = body;
            for (int frame = 0; frame < 60; ++frame) {
                const float center = entities.GetComponent<LocationComponent>(player).loc.x + 64.0f;
                if (center >= targetX + 8.0f) {
                    keys.keydown[Key::Right] = false;
                }
                previousBoxes.Run(&engine, &engine);
                input.Run(&engine, &engine);
                gravity.Run(&engine, &engine);
                movement.Run(&engine, &engine);
                collision.Run(&engine, &engine);
                keys.lastKeydown = keys.keydown;
                const auto box = Game::GetWorldBox(entities, player);
                if (entities.GetComponent<CollisionComponent>(player).onGround &&
                    box.topLeft.x + box.width > targetX && box.topLeft.y + box.height == targetY) {
                    return true;
                }
            }
            const auto box = Game::GetWorldBox(entities, player);
            std::cerr << "Jump from edge " << edgeX << " at " << takeoffY << " to " << targetX
                      << " at " << targetY << " finished at " << box.topLeft.x + box.width
                      << ", " << box.topLeft.y + box.height << '\n';
            return false;
        };

        float x = stairs.startX;
        float previousY = Game::kStairFloor;
        for (const int height : stairs.left) {
            if (height == 0) {
                break;
            }
            const float y = Game::kStairFloor - height * Game::kStairTileSize;
            if (y < previousY) {
                Check(jump(x, previousY, x, y), "Every stair rise should be reachable without a dash");
            }
            previousY = y;
            x += Game::kStairTileSize;
        }
        const float rightX = x + stairs.gap;
        const float rightY = Game::kStairFloor - stairs.right.front() * Game::kStairTileSize;
        Check(jump(x, previousY, rightX, rightY), "Every vine gap should be crossable without a dash");
        if (stairs.right.front() >= 3) {
            const float ledgeX = rightX - Game::kStairTileSize;
            const float ledgeY = Game::kStairFloor - 2.0f * Game::kStairTileSize;
            Check(jump(ledgeX, Game::kStairFloor, ledgeX, ledgeY) && jump(rightX, ledgeY, rightX, rightY),
                  "The rescue ledge should give players a way out of a deep gap");
        } else {
            Check(jump(rightX, Game::kStairFloor, rightX, rightY),
                  "The early gap should remain escapable before Eleven unlocks her powers");
        }
    }
}

// AI-assisted: verify the vine's sprite frames, damage timing, grab, and defeat.
void TestVineAttackAndDefeat() {
    TestEngine engine;
    auto& entities = engine.entities;
    Game::GameAssets assets;
    assets.vineIdleFrames = {1, 2, 3, 4};
    assets.vineAttackFrames = {5, 6, 7, 8, 9, 10};
    assets.vineDeathFrames = {11, 12, 13, 14, 15};
    const auto vineID = Game::CreateStaircase(entities, assets, {}, Game::kStaircases.front());
    const auto root = entities.GetComponent<LocationComponent>(vineID).loc;
    auto& vine = entities.GetComponent<Game::VineComponent>(vineID);
    const auto player = entities.CreateEntity("player");
    entities.AddComponent(player, LocationComponent{{root.x - 72.0f, root.y - 246.0f}});
    entities.AddComponent(player, MovementComponent{});
    entities.AddComponent(player, GravityComponent{{0.0f, 1.0f}});
    entities.AddComponent(player, InputComponent{player});
    entities.AddComponent(player, AnimationComponent{});
    entities.AddComponent(player, Game::PlayerComponent{});
    const Point2D respawnPoint{64.0f, 584.0f};
    entities.AddComponent(player, RespawnComponent{respawnPoint});
    CollisionComponent body{};
    body.collisionBox = {{40.0f, 25.0f}, 48.0f, 95.0f};
    entities.AddComponent(player, body);
    const auto session = entities.CreateEntity("session");
    entities.AddComponent(session, SceneComponent{SceneMode::Playing});
    entities.AddComponent(session, Game::GameSessionComponent{player, 0, 0, 0});

    Game::GameLogicSystem<TEST_COMPONENTS> logic(assets, {});
    AnimationSystem<TEST_COMPONENTS> animation;
    auto& playerState = entities.GetComponent<Game::PlayerComponent>(player);
    logic.Run(&engine, &engine);
    Check(vine.state == Game::VineState::Warning && playerState.health == 5 &&
              entities.GetComponent<SpriteComponent>(vineID).tint != sf::Color::White,
          "A nearby player should see a safe red warning");
    for (int frame = 0; frame < vine.warningFrames; ++frame) {
        logic.Run(&engine, &engine);
    }
    Check(vine.state == Game::VineState::Attacking &&
              entities.GetComponent<AnimationComponent>(vineID).frames[0] == assets.vineAttackFrames[0],
          "The warning should lead into the registered attack animation");
    for (int frame = 0; frame < vine.attackFrameTicks; ++frame) {
        animation.Run(&engine, &engine);
        logic.Run(&engine, &engine);
    }
    const auto respawned = entities.GetComponent<LocationComponent>(player).loc;
    Check(playerState.health == 5 && respawned.x == respawnPoint.x &&
              respawned.y == respawnPoint.y,
          "Touching the extending vine should immediately respawn the player");

    for (int frame = 0; frame < 6 * vine.attackFrameTicks &&
                        vine.state == Game::VineState::Attacking; ++frame) {
        animation.Run(&engine, &engine);
        logic.Run(&engine, &engine);
    }
    Check(vine.state == Game::VineState::Recovering && vine.framesLeft == vine.recoveryFrames,
          "The vine should retract and enter its cooldown");
    const auto sprite = entities.GetComponent<SpriteComponent>(vineID);
    Check(sprite.bounds.topLeft.y + sprite.bounds.height == 0.0f &&
              entities.GetComponent<LocationComponent>(vineID).loc.y == root.y,
          "Changing animations should keep the vine rooted to the floor");

    const auto fireAtRoot = [&]() {
        const auto shot = entities.CreateEntity("projectile");
        entities.AddComponent(shot, LocationComponent{{root.x - 20.0f, root.y - 60.0f}});
        entities.AddComponent(shot, SpriteComponent{1, {{0.0f, 0.0f}, 40.0f, 40.0f}, true});
        entities.AddComponent(shot, Game::ProjectileComponent{});
        logic.Run(&engine, &engine);
        return shot;
    };
    const auto unpowered = fireAtRoot();
    Check(vine.health == 2, "Eleven should not be able to defeat a vine before the Eggos");
    entities.RemoveEntity(unpowered);
    playerState.hasPowers = true;
    fireAtRoot();
    Check(vine.health == 1, "One powered projectile should damage the vine");
    fireAtRoot();
    Check(vine.state == Game::VineState::Dead &&
              entities.GetComponent<AnimationComponent>(vineID).frames[0] == assets.vineDeathFrames[0],
          "The second powered projectile should disable the vine and start its death frames");
    for (int frame = 0; frame < 30; ++frame) {
        animation.Run(&engine, &engine);
        logic.Run(&engine, &engine);
    }
    Check(!entities.IsValid(vineID), "The vine should be removed after the death animation");
}

template <std::size_t FrameCount>
void RegisterStrip(SpriteManager& sprites, const std::string& path,
                   unsigned int width, unsigned int height) {
    for (std::size_t frame = 0; frame < FrameCount; ++frame) {
        const auto left = static_cast<unsigned int>(frame) * width / FrameCount;
        const auto right = static_cast<unsigned int>(frame + 1) * width / FrameCount;
        static_cast<void>(sprites.RegisterTexture(
            path, {{static_cast<float>(left), 0.0f},
                   static_cast<float>(right - left), static_cast<float>(height)}));
    }
}

void TestCustomAssetAtlasFits() {
    sf::Context context;
    SpriteManager sprites;
    RegisterStrip<4>(sprites, "assets/player/eleven_idle.png", 512, 128);
    RegisterStrip<6>(sprites, "assets/player/eleven_run.png", 768, 128);
    RegisterStrip<4>(sprites, "assets/player/eleven_jump.png", 512, 128);
    RegisterStrip<5>(sprites, "assets/player/eleven_attack.png", 640, 128);
    RegisterStrip<4>(sprites, "assets/player/eleven_hurt.png", 512, 128);

    RegisterStrip<6>(sprites, "assets/enemies/Demogorgan Run Cycle.png", 2172, 724);
    RegisterStrip<5>(sprites, "assets/enemies/Demogorgan death.png", 1983, 793);
    RegisterStrip<4>(sprites, "assets/enemies/vecna_idle.png", 768, 192);
    RegisterStrip<5>(sprites, "assets/enemies/vecna_attack.png", 960, 192);
    RegisterStrip<6>(sprites,
        "assets/effects/Telekinetic Energy Projectile Sprite Sheet-1.png", 2172, 724);
    RegisterStrip<6>(sprites,
        "assets/effects/Neon Psychic Impact Sprite Sheet-3.png", 2172, 724);
    RegisterStrip<8>(sprites, "assets/effects/portal.png", 2172, 724);

    const std::array<std::pair<std::string, Rect>, 14> stillImages{{
        {"assets/backgrounds/layer1_red_sky.png", {{0.0f, 0.0f}, 1536.0f, 512.0f}},
        {"assets/backgrounds/layer2_dead_forest.png", {{0.0f, 0.0f}, 1536.0f, 512.0f}},
        {"assets/backgrounds/layer3_foreground.png", {{0.0f, 0.0f}, 1536.0f, 512.0f}},
        {"assets/environment/ground (1).png", {{0.0f, 230.0f}, 1254.0f, 1024.0f}},
        {"assets/environment/platform (1).png", {{0.0f, 0.0f}, 1774.0f, 887.0f}},
        {"assets/environment/gate (1).png", {{0.0f, 0.0f}, 443.0f, 1774.0f}},
        {"assets/effects/Glowing Crimson Spore Sprite-5.png",
         {{0.0f, 0.0f}, 1261.0f, 1247.0f}},
        {"assets/collectibles/Retro Eggo Waffles Box Sprite-1.png",
         {{0.0f, 0.0f}, 1254.0f, 1254.0f}},
        {"assets/collectibles/Retro Pixel-Art Walkie-Talkie-2.png",
         {{0.0f, 0.0f}, 1254.0f, 1254.0f}},
        {"assets/collectibles/Vintage Pixel Art First-Aid Kit-3.png",
         {{0.0f, 0.0f}, 1254.0f, 1254.0f}},
        {"assets/collectibles/compass.png", {{0.0f, 0.0f}, 1254.0f, 1254.0f}},
        {"assets/environment/vines (1).png", {{0.0f, 0.0f}, 724.0f, 724.0f}},
        {"assets/environment/vines (1).png", {{724.0f, 0.0f}, 724.0f, 724.0f}},
        {"assets/environment/vines (1).png", {{1448.0f, 0.0f}, 724.0f, 724.0f}}
    }};
    for (const auto& [path, rect] : stillImages) {
        const unsigned int maxDimension =
            path.find("assets/backgrounds/") == 0 ? 1024U : 384U;
        static_cast<void>(sprites.RegisterTexture(path, rect, maxDimension));
    }
    static_cast<void>(sprites.RegisterTexture("assets/environment/terrain_top.png",
        {{0.0f, 0.0f}, 64.0f, 64.0f}));
    static_cast<void>(sprites.RegisterTexture("assets/environment/terrain_block.png",
        {{179.0f, 358.0f}, 896.0f, 896.0f}, 128U));
    RegisterStrip<4>(sprites, "assets/enemies/vine_idle.png", 512, 256);
    RegisterStrip<6>(sprites, "assets/enemies/vine_attack.png", 768, 256);
    RegisterStrip<5>(sprites, "assets/enemies/vine_death.png", 640, 256);

    sprites.Finalize();
    Check(sprites.GetTexture(0).getSize().x <= sf::Texture::getMaximumSize(),
          "The packed custom-art atlas should fit the graphics device limit");
}

void TestShaderFilesLoad() {
    sf::Context context;
    SpriteManager sprites;
    const auto firstHeroFrame = sprites.RegisterTexture(
        "assets/player/eleven_idle.png", {{0.0f, 0.0f}, 128.0f, 128.0f});
    std::vector<SpriteID> frames{firstHeroFrame};
    for (int frame = 1; frame < 4; ++frame) {
        const auto id = sprites.RegisterTexture(
            "assets/player/eleven_idle.png",
            {{static_cast<float>(frame * 128), 0.0f}, 128.0f, 128.0f});
        frames.push_back(id);
        const auto& rect = sprites.GetTextureRect(id);
        Check(rect.size.x > 0 && rect.size.y > 0,
              "Hero frames should be packed into the atlas");
    }
    const auto customFrame = sprites.RegisterTexture(
        "assets/effects/Telekinetic Energy Projectile Sprite Sheet-1.png",
        {{0.0f, 0.0f}, 362.0f, 724.0f});
    const auto duplicateHeroFrame = sprites.RegisterTexture(
        "assets/player/eleven_idle.png", {{0.0f, 0.0f}, 128.0f, 128.0f}, 128U);
    sprites.Finalize();
    Check(sprites.GetTextureRect(firstHeroFrame).position !=
              sprites.GetTextureRect(duplicateHeroFrame).position,
          "The portal shader test requires two atlas positions");
    const auto& atlas = sprites.GetTexture();
    const auto atlasSize = atlas.getSize();
    for (const auto id : frames) {
        Check(&atlas == &sprites.GetTexture(id),
              "Registered animation frames should share the atlas texture");
        const auto& rect = sprites.GetTextureRect(id);
        Check(rect.position.x + rect.size.x <= static_cast<int>(atlasSize.x) &&
              rect.position.y + rect.size.y <= static_cast<int>(atlasSize.y),
              "Packed frames should fit within the atlas");
    }
    Check(&sprites.GetTexture(customFrame) == &sprites.GetTexture(firstHeroFrame),
          "Player and effect frames should share the same atlas");
    Check(!sprites.GetTexture(firstHeroFrame).isSmooth(),
          "The shared atlas should preserve crisp pixel art");

    ShaderManager shaders;
    const auto psychic = shaders.RegisterFragmentShader("assets/shaders/psychic_glow.frag");
    const auto portal = shaders.RegisterFragmentShader("assets/shaders/portal_distortion.frag",
                                                       ShaderTextureMode::SpriteRegion);
    Check(psychic != portal, "The two effects should have separate shader resources");
    Check(!shaders.UsesSpriteRegion(psychic) && shaders.UsesSpriteRegion(portal),
          "Only the portal shader should require a sprite region");

    constexpr unsigned int frameSize = 128;
    sf::RenderTexture output({2 * frameSize, frameSize});
    output.clear(sf::Color::Transparent);
    shaders.SetFloat(portal, "time", 0.35f);
    sf::RenderStates states(sf::BlendNone);
    states.shader = &shaders.GetShader(portal);
    shaders.SetSpriteRegion(portal, sprites.GetTextureRect(firstHeroFrame), atlasSize);
    output.draw(sprites.GetSprite(firstHeroFrame), states);
    shaders.SetSpriteRegion(portal, sprites.GetTextureRect(duplicateHeroFrame), atlasSize);
    auto duplicate = sprites.GetSprite(duplicateHeroFrame);
    duplicate.setPosition({static_cast<float>(frameSize), 0.0f});
    output.draw(duplicate, states);
    output.display();

    const auto pixels = output.getTexture().copyToImage();
    bool hasVisiblePixels = false;
    for (unsigned int y = 0; y < frameSize; ++y) {
        for (unsigned int x = 0; x < frameSize; ++x) {
            const auto color = pixels.getPixel({x, y});
            hasVisiblePixels = hasVisiblePixels || color.a > 0;
            Check(color == pixels.getPixel({x + frameSize, y}),
                  "Portal distortion should produce the same result anywhere in the atlas");
        }
    }
    Check(hasVisiblePixels, "The portal shader should sample visible pixels from the atlas");
}

// AI-assisted: resizing should change the viewport, not the game coordinates.
void TestWindowResizeKeepsGameFraming() {
    WindowManager windowManager(1024, 768, "Resize test");
    const auto window = windowManager.GetWindow();
    window->setVisible(false);

    WindowManager sceneWindow(window);
    sceneWindow.SetWorldCenter({764.0f, 640.0f});
    sceneWindow.SetWorldScale(2.0f);

    struct ResizeCase {
        sf::Vector2u windowSize;
        sf::IntRect viewport;
    };
    const std::array<ResizeCase, 3> cases{{
        {{960, 480}, {{160, 0}, {640, 480}}},
        {{480, 720}, {{0, 180}, {480, 360}}},
        {{1024, 768}, {{0, 0}, {1024, 768}}},
    }};
    for (const auto& resize : cases) {
        window->setSize(resize.windowSize);
        windowManager.UpdateViewport();

        Check(window->getViewport(window->getView()) == resize.viewport,
              "Resizing should keep the game view centered and proportional");
        const auto bounds = sceneWindow.GetWindowBounds();
        Check(bounds.width == 1024.0f && bounds.height == 768.0f,
              "HUD and scene coordinates should keep the original dimensions");
        const auto screen = sceneWindow.WorldToWindow(Point2D{964.0f, 700.0f});
        const auto world = sceneWindow.WindowToWorld(screen);
        Check(screen.x == 612.0f && screen.y == 414.0f && world.x == 964.0f && world.y == 700.0f,
              "Resizing should keep the camera's world-to-screen mapping fixed");
    }
}

int main() {
    TestSceneTransitionsAndSingleAttack();
    TestConfigurableEnemyHitCounts();
    TestProjectilesStopAtWalls();
    TestOneWayPlatformsAndDropThrough();
    TestDashAvoidsContactDamage();
    TestVecnaChasesAndHitsHarder();
    TestVecnaSettlesBelowPlatform();
    TestFallRespawnsPlayerAndCamera();
    TestGrabberRespawnsPlayer();
    TestEnemiesSpawnOnSolidGround();
    TestEnemiesSpawnBetweenCombatGates();
    TestSectionActivatesBeforePowerPickup();
    TestCollectiblesAndStoryGatedPortal();
    TestLoopingAndOneShotAnimations();
    TestStaircaseJumps();
    TestVineAttackAndDefeat();
    TestCustomAssetAtlasFits();
    TestShaderFilesLoad();
    TestWindowResizeKeepsGameFraming();
    return 0;
}
