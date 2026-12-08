#include <stdexcept>

#include "AnimationSystem.h"
#include "ECSEngine.h"
#include "GameComponents.h"
#include "GameSystems.h"
#include <SFML/Window/Context.hpp>

using namespace ECSEngine;

#define TEST_COMPONENTS                                                                            \
    LocationComponent, MovementComponent, CollisionComponent, SpriteComponent, SpawnComponent,     \
        CameraComponent, CameraFollower, InputComponent, GravityComponent, CameraShake,             \
        ScoreComponent, RespawnComponent, AnimationComponent, SceneComponent, Game::PlayerComponent, \
        Game::EnemyComponent, Game::ProjectileComponent, Game::CollectibleComponent,               \
        Game::GateComponent, Game::CombatZoneComponent, Game::PortalComponent,                       \
        Game::ParticleComponent, Game::GameSessionComponent

class TestEngine : public EngineView<TEST_COMPONENTS> {
public:
    SoundManager& GetSoundManager() override { return sounds; }
    ShaderManager& GetShaderManager() override { return shaders; }
    SpriteManager& GetSpriteManager() override { return sprites; }
    EntityManager<TEST_COMPONENTS>& GetEntityManager() override { return entities; }
    WindowManager& GetWindowManager() override { throw std::runtime_error("No test window"); }

    SoundManager sounds;
    ShaderManager shaders;
    SpriteManager sprites;
    EntityManager<TEST_COMPONENTS> entities;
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
    entities.AddComponent(player, Game::PlayerComponent{});
    entities.AddComponent(player, AnimationComponent{});

    const auto session = entities.CreateEntity("session");
    entities.AddComponent(session, SceneComponent{});
    entities.AddComponent(session, Game::GameSessionComponent{player, 0, 0, 0});

    Game::GameAssets assets;
    assets.attackFrames.fill(1);
    assets.projectileFrames.fill(2);
    Game::SceneManagerSystem<TEST_COMPONENTS> sceneSystem;
    Game::GameLogicSystem<TEST_COMPONENTS> logic(assets, {});
    auto& input = entities.GetComponent<InputComponent>(player);

    SetKey(input, Key::Enter, true);
    sceneSystem.Run(&engine);
    Check(entities.GetComponent<SceneComponent>(session).mode == SceneMode::Playing,
          "Enter should start the game");
    SetKey(input, Key::Enter, false);

    SetKey(input, Key::Escape, true);
    sceneSystem.Run(&engine);
    Check(entities.GetComponent<SceneComponent>(session).mode == SceneMode::Paused,
          "Escape should pause the game");
    const auto pausedFrames = entities.GetComponent<Game::GameSessionComponent>(session).playFrames;
    logic.Run(&engine);
    Check(entities.GetComponent<Game::GameSessionComponent>(session).playFrames == pausedFrames,
          "Gameplay timers should stop while paused");

    SetKey(input, Key::Escape, false);
    sceneSystem.Run(&engine);
    SetKey(input, Key::Escape, true);
    sceneSystem.Run(&engine);
    Check(entities.GetComponent<SceneComponent>(session).mode == SceneMode::Playing,
          "Escape should resume the game");
    SetKey(input, Key::Escape, false);

    SetKey(input, Key::F, true);
    logic.Run(&engine);
    Check(!entities.GetComponent<Game::PlayerComponent>(player).attacking,
          "Attacks should be ignored before powers are unlocked");
    Check(CountProjectiles(entities) == 0,
          "No projectile should be created before powers are unlocked");

    SetKey(input, Key::F, false);
    entities.GetComponent<Game::PlayerComponent>(player).hasPowers = true;
    logic.Run(&engine);
    SetKey(input, Key::F, true);
    logic.Run(&engine);
    Check(entities.GetComponent<Game::PlayerComponent>(player).attacking,
          "A fresh F press should start the attack animation");
    Check(entities.GetComponent<Game::PlayerComponent>(player).attackCooldown == 30,
          "An attack should begin the half-second cooldown");

    entities.GetComponent<AnimationComponent>(player).currentFrame = 2;
    logic.Run(&engine);
    Check(CountProjectiles(entities) == 1,
          "The projectile should spawn once on the selected attack frame");
    logic.Run(&engine);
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
        logic.Run(&engine);
        Check(entities.IsValid(boss), "The boss should survive fewer than ten hits");
    }
    Check(entities.GetComponent<Game::EnemyComponent>(boss).health == 1,
          "The boss hit-point value should be configurable");

    const auto lastProjectile = entities.CreateEntity("projectile");
    entities.AddComponent(lastProjectile, LocationComponent{{500.0f, 500.0f}});
    entities.AddComponent(lastProjectile, SpriteComponent{1, {{0.0f, 0.0f}, 40.0f, 40.0f}, true});
    entities.AddComponent(lastProjectile, Game::ProjectileComponent{1, 1, 90});
    logic.Run(&engine);
    Check(!entities.IsValid(boss), "The tenth hit should defeat the boss");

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
        logic.Run(&engine);
    }
    Check(!entities.IsValid(normal), "Two hits should defeat a normal enemy");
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
    logic.Run(&engine);
    Check(entities.GetComponent<Game::PlayerComponent>(player).health == 5,
          "An active dash should prevent enemy contact damage");

    input.lastDash = kDashIntervalFrames - kDashDurationFrames;
    logic.Run(&engine);
    Check(entities.GetComponent<Game::PlayerComponent>(player).health == 4,
          "Enemy contact should damage the player after the dash ends");
}

void TestEnemiesWaitForPowerPickup() {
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

    const auto session = entities.CreateEntity("session");
    entities.AddComponent(session, SceneComponent{SceneMode::Playing});
    entities.AddComponent(session, Game::GameSessionComponent{player, 0, 0, 1200});

    Game::GameLogicSystem<TEST_COMPONENTS> logic(Game::GameAssets{}, {});
    logic.Run(&engine);
    Check(CountEnemies(entities) == 0,
          "Neither the initial wave nor combat zones should spawn enemies before pickup");
    Check(!entities.GetComponent<Game::CombatZoneComponent>(zone).activated,
          "A zone should wait for the power pickup before activating");

    entities.GetComponent<Game::PlayerComponent>(player).hasPowers = true;
    logic.Run(&engine);
    Check(CountEnemies(entities) == 2,
          "A combat zone should spawn enemies after the player unlocks powers");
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
    system.Run(&engine);
    Check(engine.entities.GetComponent<AnimationComponent>(entity).currentFrame == 1,
          "Animation should advance to the next frame");
    system.Run(&engine);
    Check(engine.entities.GetComponent<AnimationComponent>(entity).currentFrame == 0,
          "Looping animation should wrap to its first frame");

    auto& oneShot = engine.entities.GetComponent<AnimationComponent>(entity);
    oneShot.currentFrame = 0;
    oneShot.loop = false;
    oneShot.playing = true;
    oneShot.finished = false;
    system.Run(&engine);
    system.Run(&engine);
    Check(oneShot.finished && !oneShot.playing && oneShot.currentFrame == 1,
          "Non-looping animation should stop on its final frame");
}

void TestShaderFilesLoad() {
    sf::Context context;
    SpriteManager sprites;
    const auto firstHeroFrame = sprites.RegisterTexture(
        "assets/spritesheet-characters-default.png", {{0.0f, 0.0f}, 128.0f, 128.0f});
    for (int frame = 1; frame < 8; ++frame) {
        const auto id = sprites.RegisterTexture(
            "assets/spritesheet-characters-default.png",
            {{0.0f, static_cast<float>(frame) * 128.0f}, 128.0f, 128.0f});
        const auto& rect = sprites.GetTextureRect(id);
        const auto size = sprites.GetTexture(id).getSize();
        Check(rect.position.y + rect.size.y <= static_cast<int>(size.y),
              "Hero animation frames should fit in the shared sheet");
        Check(&sprites.GetTexture(firstHeroFrame) == &sprites.GetTexture(id),
              "Animation frames from one sheet should share the cached texture");
    }

    ShaderManager shaders;
    const auto psychic = shaders.RegisterFragmentShader("assets/shaders/psychic_glow.frag");
    const auto portal =
        shaders.RegisterFragmentShader("assets/shaders/portal_distortion.frag", false);
    Check(psychic != portal, "The two effects should have separate shader resources");
}

int main() {
    TestSceneTransitionsAndSingleAttack();
    TestConfigurableEnemyHitCounts();
    TestDashAvoidsContactDamage();
    TestEnemiesWaitForPowerPickup();
    TestLoopingAndOneShotAnimations();
    TestShaderFilesLoad();
    return 0;
}
