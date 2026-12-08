#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "AnimationComponent.h"
#include "CameraComponent.h"
#include "CameraComponent.h"
#include "CollisionComponent.h"
#include "GameComponents.h"
#include "GravitySystem.h"
#include "InputComponent.h"
#include "Keyboard.h"
#include "LocationComponent.h"
#include "MovementSystem.h"
#include "Respawn.h"
#include "SceneComponent.h"
#include "SoundManager.h"
#include "SpriteComponent.h"
#include "SystemManager.h"

namespace Game {

inline bool Pressed(const ECSEngine::InputComponent& input, unsigned int key) {
    return input.keydown[key] && !input.lastKeydown[key];
}

inline bool PausePressed(const ECSEngine::InputComponent& input) {
    return Pressed(input, ECSEngine::Key::P) || Pressed(input, ECSEngine::Key::Escape);
}

template <typename... Components>
ECSEngine::Rect GetWorldBox(ECSEngine::EntityManager<Components...>& entities,
                            ECSEngine::EntityID id) {
    const auto& location = entities.template GetComponent<ECSEngine::LocationComponent>(id);
    const auto& collision = entities.template GetComponent<ECSEngine::CollisionComponent>(id);
    return {{location.loc.x + collision.collisionBox.topLeft.x,
             location.loc.y + collision.collisionBox.topLeft.y},
            collision.collisionBox.width, collision.collisionBox.height};
}

inline ECSEngine::Rect GetEnemyCollisionBox(bool boss) {
    return boss ? ECSEngine::Rect{{28.0f, 30.0f}, 152.0f, 164.0f}
                : ECSEngine::Rect{{28.0f, 24.0f}, 72.0f, 136.0f};
}

inline bool Overlaps(const ECSEngine::Rect& first, const ECSEngine::Rect& second) {
    return first.topLeft.x < second.topLeft.x + second.width &&
           first.topLeft.x + first.width > second.topLeft.x &&
           first.topLeft.y < second.topLeft.y + second.height &&
           first.topLeft.y + first.height > second.topLeft.y;
}

template <typename... Components>
ECSEngine::EntityID FindSceneEntity(ECSEngine::EntityManager<Components...>& entities) {
    for (const ECSEngine::Entity& entity : entities) {
        const auto id = entity.GetID();
        if (entities.IsValid(id) &&
            entities.template HasComponent<ECSEngine::SceneComponent>(id) &&
            entities.template HasComponent<GameSessionComponent>(id)) {
            return id;
        }
    }
    return ECSEngine::EntityManager<Components...>::kNullComponent;
}

template <typename... Components>
void SetAnimation(ECSEngine::EntityManager<Components...>& entities,
                  ECSEngine::EntityID id, const GameAssets& assets,
                  AnimationState state, bool restart = false) {
    auto& player = entities.template GetComponent<PlayerComponent>(id);
    auto& animation = entities.template GetComponent<ECSEngine::AnimationComponent>(id);
    if (!restart && player.animationState == state && !animation.finished) {
        return;
    }

    player.animationState = state;
    animation.currentFrame = 0;
    animation.frameTicks = 0;
    animation.playing = true;
    animation.finished = false;
    animation.loop = state != AnimationState::Attacking;
    animation.ticksPerFrame = kAnimationTicksPerFrame;

    const auto copyFrames = [&animation](const auto& frames) {
        animation.frameCount = frames.size();
        std::copy(frames.begin(), frames.end(), animation.frames.begin());
    };
    switch (state) {
        case AnimationState::Idle:
            copyFrames(assets.idleFrames);
            break;
        case AnimationState::Running:
            copyFrames(assets.runningFrames);
            break;
        case AnimationState::Jumping:
            copyFrames(assets.jumpingFrames);
            break;
        case AnimationState::Attacking:
            copyFrames(assets.attackFrames);
            break;
        case AnimationState::TakingDamage:
            copyFrames(assets.damageFrames);
            break;
    }
}

template <typename... Components>
void SetGate(ECSEngine::EntityManager<Components...>& entities,
             ECSEngine::EntityID id, bool closed) {
    auto& gate = entities.template GetComponent<GateComponent>(id);
    if (gate.closed == closed) {
        return;
    }
    gate.closed = closed;
    auto& sprite = entities.template GetComponent<ECSEngine::SpriteComponent>(id);
    sprite.tint = closed ? sf::Color::White : sf::Color(255, 255, 255, 0);
    if (entities.template HasComponent<ECSEngine::CollisionComponent>(id)) {
        entities.template RemoveComponent<ECSEngine::CollisionComponent>(id);
    }
}

template <typename... Components, std::size_t FrameCount>
void SetEnemyAnimation(ECSEngine::EntityManager<Components...>& entities,
                       ECSEngine::EntityID id,
                       const std::array<ECSEngine::SpriteID, FrameCount>& frames,
                       bool loop, bool restart = false) {
    auto& animation = entities.template GetComponent<ECSEngine::AnimationComponent>(id);
    if (!restart && animation.frameCount == frames.size() &&
        animation.frames[0] == frames[0] && !animation.finished) {
        return;
    }
    std::copy(frames.begin(), frames.end(), animation.frames.begin());
    animation.frameCount = frames.size();
    animation.currentFrame = 0;
    animation.frameTicks = 0;
    animation.ticksPerFrame = 6;
    animation.loop = loop;
    animation.playing = true;
    animation.finished = false;
}

template <typename... Components>
ECSEngine::EntityID CreateEnemy(ECSEngine::EntityManager<Components...>& entities,
                                const GameAssets& assets, const GameBalance& balance,
                                ECSEngine::Point2D position, int zoneIndex,
                                ECSEngine::EntityID zoneEntity, bool boss) {
    const auto id = entities.CreateEntity(boss ? "rift-warden" : "riftling");
    entities.template AddComponent<ECSEngine::LocationComponent>(
        id, ECSEngine::LocationComponent{position});
    entities.template AddComponent<ECSEngine::MovementComponent>(
        id, ECSEngine::MovementComponent{{0.0f, 0.0f}});
    entities.template AddComponent<ECSEngine::GravityComponent>(
        id, ECSEngine::GravityComponent{{0.0f, 0.35f}});
    // AI-assisted: align a planted frame's feet with the bottom of the collision box.
    const auto collisionBox = GetEnemyCollisionBox(boss);
    const float spriteHeight = boss ? 208.0f : 176.0f;
    const float footRatio = boss ? 181.0f / 192.0f : 578.0f / 724.0f;
    const float spriteOffsetY = collisionBox.topLeft.y + collisionBox.height -
                                spriteHeight * footRatio;
    ECSEngine::SpriteComponent sprite{
        boss ? assets.bossIdleFrames[0] : assets.enemyRunFrames[0],
        {{0.0f, spriteOffsetY}, boss ? 208.0f : 128.0f, spriteHeight}, true};
    sprite.layer = 5;
    entities.template AddComponent<ECSEngine::SpriteComponent>(id, sprite);

    ECSEngine::AnimationComponent animation{};
    if (boss) {
        std::copy(assets.bossIdleFrames.begin(), assets.bossIdleFrames.end(),
                  animation.frames.begin());
        animation.frameCount = assets.bossIdleFrames.size();
    } else {
        std::copy(assets.enemyRunFrames.begin(), assets.enemyRunFrames.end(),
                  animation.frames.begin());
        animation.frameCount = assets.enemyRunFrames.size();
    }
    animation.loop = true;
    entities.template AddComponent<ECSEngine::AnimationComponent>(id, animation);

    ECSEngine::CollisionComponent collision{};
    collision.staticEntity = false;
    collision.collisionBox = collisionBox;
    collision.previousCollisionBox = {
        {position.x + collision.collisionBox.topLeft.x,
         position.y + collision.collisionBox.topLeft.y},
        collision.collisionBox.width, collision.collisionBox.height};
    entities.template AddComponent<ECSEngine::CollisionComponent>(id, collision);

    EnemyComponent enemy;
    enemy.health = boss ? balance.bossHits : balance.normalEnemyHits;
    enemy.maxHealth = enemy.health;
    enemy.damage = boss ? balance.bossContactDamage : 1;
    enemy.zoneIndex = zoneIndex;
    enemy.zoneEntity = zoneEntity;
    enemy.speed = boss ? balance.bossSpeed : balance.normalEnemySpeed;
    enemy.boss = boss;
    entities.template AddComponent<EnemyComponent>(id, enemy);
    return id;
}

template <typename... Components>
void CreateProjectile(ECSEngine::EntityManager<Components...>& entities,
                      const GameAssets& assets, const GameBalance& balance,
                      ECSEngine::Point2D playerPosition, int facing) {
    const auto id = entities.CreateEntity("psychic-projectile");
    const ECSEngine::Point2D position{
        playerPosition.x + (facing > 0 ? 72.0f : -40.0f),
        playerPosition.y + 48.0f};
    entities.template AddComponent<ECSEngine::LocationComponent>(
        id, ECSEngine::LocationComponent{position});
    entities.template AddComponent<ECSEngine::MovementComponent>(id, ECSEngine::MovementComponent{
                                            {14.0f * static_cast<float>(facing), 0.0f}});
    ECSEngine::SpriteComponent sprite{assets.projectileFrames[0],
                                      {{0.0f, 0.0f}, 40.0f, 40.0f}, true};
    sprite.layer = 15;
    sprite.flipHorizontal = facing < 0;
    sprite.shaderID = assets.projectileShader;
    entities.template AddComponent<ECSEngine::SpriteComponent>(id, sprite);
    ECSEngine::AnimationComponent animation;
    std::copy(assets.projectileFrames.begin(), assets.projectileFrames.end(),
              animation.frames.begin());
    animation.frameCount = assets.projectileFrames.size();
    animation.ticksPerFrame = 3;
    animation.loop = true;
    entities.template AddComponent<ECSEngine::AnimationComponent>(id, animation);
    entities.template AddComponent<ProjectileComponent>(id, ProjectileComponent{
                                            facing, 1, balance.projectileLifetimeFrames});
}

template <typename... Components>
void CreateImpactParticles(ECSEngine::EntityManager<Components...>& entities,
                           const GameAssets& assets, ECSEngine::Point2D position) {
    const auto effect = entities.CreateEntity("psychic-impact-animation");
    entities.template AddComponent<ECSEngine::LocationComponent>(
        effect, ECSEngine::LocationComponent{position});
    ECSEngine::SpriteComponent effectSprite{
        assets.impactFrames[0], {{0.0f, 0.0f}, 88.0f, 88.0f}, true};
    effectSprite.layer = 20;
    effectSprite.shaderID = assets.projectileShader;
    entities.template AddComponent<ECSEngine::SpriteComponent>(effect, effectSprite);
    ECSEngine::AnimationComponent effectAnimation;
    std::copy(assets.impactFrames.begin(), assets.impactFrames.end(),
              effectAnimation.frames.begin());
    effectAnimation.frameCount = assets.impactFrames.size();
    effectAnimation.ticksPerFrame = 3;
    effectAnimation.loop = false;
    entities.template AddComponent<ECSEngine::AnimationComponent>(effect, effectAnimation);
    entities.template AddComponent<ParticleComponent>(effect, ParticleComponent{18, sf::Color::White});

    constexpr std::array<sf::Color, 3> colors{
        sf::Color(76, 174, 255), sf::Color(177, 108, 255), sf::Color(255, 255, 255)};
    for (int index = 0; index < 3; ++index) {
        const auto id = entities.CreateEntity("psychic-impact");
        const float angle = static_cast<float>(index) * 1.04719755f;
        const float speed = 3.0f + static_cast<float>(index % 2);
        entities.template AddComponent<ECSEngine::LocationComponent>(
            id, ECSEngine::LocationComponent{position});
        entities.template AddComponent<ECSEngine::MovementComponent>(
            id, ECSEngine::MovementComponent{
                                                {std::cos(angle) * speed,
                                                 std::sin(angle) * speed}});
        ECSEngine::SpriteComponent sprite{assets.impactFrames[index],
                                          {{0.0f, 0.0f}, 16.0f, 16.0f}, true};
        sprite.layer = 20;
        sprite.tint = colors[static_cast<std::size_t>(index) % colors.size()];
        sprite.shaderID = assets.projectileShader;
        entities.template AddComponent<ECSEngine::SpriteComponent>(id, sprite);
        entities.template AddComponent<ParticleComponent>(id, ParticleComponent{18, sprite.tint});
    }
}

template <typename... Components>
class GameSceneSystem : public ECSEngine::System<Components...> {
public:
    using PauseAction = std::function<void(ECSEngine::EngineView<Components...>*)>;

    explicit GameSceneSystem(PauseAction showPause) : mShowPause(std::move(showPause)) {}

    const std::string& GetName() const override {
        static const std::string name("GameSceneSystem");
        return name;
    }

    ECSEngine::tSystemReturn Run(ECSEngine::EngineView<Components...>* engine,
                                 ECSEngine::SceneView<Components...>* sceneView) override {
        auto& entities = sceneView->GetEntityManager();
        const auto sceneID = FindSceneEntity(entities);
        if (sceneID == ECSEngine::EntityManager<Components...>::kNullComponent) {
            return ECSEngine::kContinue;
        }

        auto& scene = entities.template GetComponent<ECSEngine::SceneComponent>(sceneID);
        const auto& session = entities.template GetComponent<GameSessionComponent>(sceneID);
        if (!entities.IsValid(session.player) ||
            !entities.template HasComponent<ECSEngine::InputComponent>(session.player)) {
            return ECSEngine::kContinue;
        }
        auto& input =
            entities.template GetComponent<ECSEngine::InputComponent>(session.player);
        const bool enter = Pressed(input, ECSEngine::Key::Enter);
        if (scene.mode == ECSEngine::SceneMode::Won && enter) {
            return ECSEngine::kExit;
        }
        if (scene.mode == ECSEngine::SceneMode::Playing && PausePressed(input)) {
            // AI-assisted: key releases during pause will go to the pause scene.
            input.keydown.reset();
            input.lastKeydown.reset();
            mShowPause(engine);
        }
        return ECSEngine::kContinue;
    }

private:
    PauseAction mShowPause;
};

template <typename... Components>
class GameLogicSystem : public ECSEngine::System<Components...> {
public:
    GameLogicSystem(GameAssets assets, GameBalance balance)
        : mAssets(std::move(assets)), mBalance(balance) {}

    const std::string& GetName() const override {
        static const std::string name("GameLogicSystem");
        return name;
    }

    ECSEngine::tSystemReturn Run(ECSEngine::EngineView<Components...>*,
                                 ECSEngine::SceneView<Components...>* scene) override {
        auto& entities = scene->GetEntityManager();
        const auto sceneID = FindSceneEntity(entities);
        if (sceneID == ECSEngine::EntityManager<Components...>::kNullComponent ||
            !ECSEngine::IsGameplayActive<Components...>(entities)) {
            return ECSEngine::kContinue;
        }

        auto& session = entities.template GetComponent<GameSessionComponent>(sceneID);
        if (!entities.IsValid(session.player)) {
            return ECSEngine::kContinue;
        }
        ++session.playFrames;
        if (RespawnFallenPlayer(entities, session)) {
            return ECSEngine::kContinue;
        }

        const float elapsedSeconds = static_cast<float>(session.playFrames) / 60.0f;
        if (mAssets.projectileShader != ECSEngine::kNoShader) {
            scene->GetShaderManager().SetFloat(mAssets.projectileShader, "time", elapsedSeconds);
        }
        if (mAssets.portalShader != ECSEngine::kNoShader) {
            scene->GetShaderManager().SetFloat(mAssets.portalShader, "time", elapsedSeconds);
        }

        UpdatePlayer(entities, session);
        UpdateCollectibles(entities, session);
        UpdateZones(entities, session);
        UpdateEnemyMovement(entities, session.player);
        UpdateProjectiles(entities, session);
        UpdateDeadEnemies(entities);
        UpdatePlayerDamage(entities, session.player);
        UpdateParticles(entities);
        UpdateSpores(entities, session.playFrames);
        UpdatePortalAvailability(entities, session, scene->GetSoundManager());
        UpdatePortalInteraction(entities, session);
        return ECSEngine::kContinue;
    }

private:
    // AI-assisted: recover from falling below the map before the camera draws this frame.
    bool RespawnFallenPlayer(ECSEngine::EntityManager<Components...>& entities,
                            const GameSessionComponent& session) {
        const auto playerID = session.player;
        const auto* location = entities.template FindComponent<ECSEngine::LocationComponent>(playerID);
        if (location == nullptr || location->loc.y < session.fallRespawnY ||
            !ECSEngine::RespawnEntity(entities, playerID)) {
            return false;
        }

        if (auto* input = entities.template FindComponent<ECSEngine::InputComponent>(playerID)) {
            input->lastDash = 0;
            input->jumpFrames = 0;
            input->wallJumpFrames = 0;
            input->wallSide = 0;
            input->dropThroughFrames = 0;
        }
        if (auto* gravity = entities.template FindComponent<ECSEngine::GravityComponent>(playerID)) {
            gravity->disabledTimer = 0;
        }
        if (auto* player = entities.template FindComponent<PlayerComponent>(playerID)) {
            player->attacking = false;
            player->projectileSpawned = false;
            player->damageAnimationFrames = 0;
            if (entities.template HasComponent<ECSEngine::AnimationComponent>(playerID)) {
                SetAnimation(entities, playerID, mAssets, AnimationState::Idle, true);
            }
        }
        if (auto* camera = entities.template FindComponent<ECSEngine::CameraComponent>(session.camera)) {
            camera->position = session.cameraStart;
        }
        if (auto* shake = entities.template FindComponent<ECSEngine::CameraShake>(session.camera)) {
            *shake = {};
        }
        return true;
    }

    void UpdatePlayer(ECSEngine::EntityManager<Components...>& entities,
                      GameSessionComponent& session) {
        const auto playerID = session.player;
        if (!entities.template HasComponent<PlayerComponent>(playerID) ||
            !entities.template HasComponent<ECSEngine::MovementComponent>(playerID) ||
            !entities.template HasComponent<ECSEngine::LocationComponent>(playerID) ||
            !entities.template HasComponent<ECSEngine::InputComponent>(playerID) ||
            !entities.template HasComponent<ECSEngine::AnimationComponent>(playerID)) {
            return;
        }

        const auto& input = entities.template GetComponent<ECSEngine::InputComponent>(playerID);
        auto& player = entities.template GetComponent<PlayerComponent>(playerID);
        auto& movement = entities.template GetComponent<ECSEngine::MovementComponent>(playerID);
        const auto velocity = movement.velocity;
        const auto position = entities.template GetComponent<ECSEngine::LocationComponent>(playerID).loc;
        if (input.keydown[ECSEngine::Key::A] || input.keydown[ECSEngine::Key::Left]) {
            player.facing = -1;
        } else if (input.keydown[ECSEngine::Key::D] || input.keydown[ECSEngine::Key::Right]) {
            player.facing = 1;
        } else if (movement.velocity.x < -0.5f) {
            player.facing = -1;
        } else if (movement.velocity.x > 0.5f) {
            player.facing = 1;
        }
        if (entities.template HasComponent<ECSEngine::SpriteComponent>(playerID)) {
            entities.template GetComponent<ECSEngine::SpriteComponent>(playerID).flipHorizontal =
                player.facing < 0;
        }

        if (player.attackCooldown > 0) {
            --player.attackCooldown;
        }
        if (Pressed(input, ECSEngine::Key::F) && player.hasPowers &&
            player.attackCooldown == 0 && !player.attacking &&
            player.damageAnimationFrames == 0) {
            player.attacking = true;
            player.projectileSpawned = false;
            player.attackCooldown = mBalance.attackCooldownFrames;
            SetAnimation(entities, playerID, mAssets, AnimationState::Attacking, true);
        }

        const auto& animation = entities.template GetComponent<ECSEngine::AnimationComponent>(playerID);
        const auto animationFrame = animation.currentFrame;
        const bool animationFinished = animation.finished;
        if (player.attacking && animationFrame == 2 && !player.projectileSpawned) {
            player.projectileSpawned = true;
            CreateProjectile(entities, mAssets, mBalance, position, player.facing);
        }
        if (player.attacking && animationFinished) {
            player.attacking = false;
        }

        if (player.damageAnimationFrames > 0) {
            --player.damageAnimationFrames;
            SetAnimation(entities, playerID, mAssets, AnimationState::TakingDamage);
        } else if (!player.attacking) {
            if (velocity.y < -1.0f) {
                SetAnimation(entities, playerID, mAssets, AnimationState::Jumping);
            } else if (std::abs(velocity.x) > 0.75f) {
                SetAnimation(entities, playerID, mAssets, AnimationState::Running);
            } else {
                SetAnimation(entities, playerID, mAssets, AnimationState::Idle);
            }
        }

    }

    void UpdateCollectibles(ECSEngine::EntityManager<Components...>& entities,
                            GameSessionComponent& session) {
        auto& player = entities.template GetComponent<PlayerComponent>(session.player);
        const auto playerPosition =
            entities.template GetComponent<ECSEngine::LocationComponent>(session.player).loc;
        const auto playerBox =
            entities.template HasComponent<ECSEngine::CollisionComponent>(session.player)
                ? GetWorldBox(entities, session.player)
                : ECSEngine::Rect{playerPosition, 64.0f, 64.0f};
        std::vector<ECSEngine::EntityID> collected;
        for (const ECSEngine::Entity& entity : entities) {
            const auto id = entity.GetID();
            if (!entities.IsValid(id) ||
                !entities.template HasComponent<CollectibleComponent>(id) ||
                !entities.template HasComponent<ECSEngine::LocationComponent>(id) ||
                !entities.template HasComponent<ECSEngine::SpriteComponent>(id)) {
                continue;
            }
            auto& collectible = entities.template GetComponent<CollectibleComponent>(id);
            auto& location =
                entities.template GetComponent<ECSEngine::LocationComponent>(id);
            const auto& sprite =
                entities.template GetComponent<ECSEngine::SpriteComponent>(id);
            location.loc.y = collectible.baseY +
                             std::sin(static_cast<float>(session.playFrames) * 0.06f +
                                      collectible.phase) * 7.0f;
            const ECSEngine::Rect collectibleBox{
                {location.loc.x + sprite.bounds.topLeft.x,
                 location.loc.y + sprite.bounds.topLeft.y},
                sprite.bounds.width, sprite.bounds.height};
            if (!Overlaps(playerBox, collectibleBox)) {
                continue;
            }

            switch (collectible.kind) {
                case CollectibleKind::PowerCore:
                    player.hasPowers = true;
                    collected.push_back(id);
                    break;
                case CollectibleKind::WalkieTalkie:
                    session.communicationEstablished = true;
                    collected.push_back(id);
                    break;
                case CollectibleKind::FirstAid:
                    if (player.health < 5) {
                        ++player.health;
                        collected.push_back(id);
                    }
                    break;
                case CollectibleKind::Compass:
                    session.compassCollected = true;
                    collected.push_back(id);
                    break;
            }
        }
        for (const auto id : collected) {
            if (id == session.powerSnack) {
                session.powerSnack = ECSEngine::EntityManager<Components...>::kNullComponent;
            }
            entities.RemoveEntity(id);
        }
    }

    void UpdateZones(ECSEngine::EntityManager<Components...>& entities,
                     GameSessionComponent& session) {
        const auto playerPosition =
            entities.template GetComponent<ECSEngine::LocationComponent>(session.player).loc;
        const auto& player =
            entities.template GetComponent<PlayerComponent>(session.player);
        std::vector<ECSEngine::EntityID> zoneIDs;
        for (const ECSEngine::Entity& entity : entities) {
            const auto id = entity.GetID();
            if (entities.IsValid(id) && entities.template HasComponent<CombatZoneComponent>(id)) {
                zoneIDs.push_back(id);
            }
        }

        for (const auto zoneID : zoneIDs) {
            auto& zone = entities.template GetComponent<CombatZoneComponent>(zoneID);
            const bool eggoConsumed =
                player.hasPowers && !entities.IsValid(session.powerSnack);
            if (!zone.activated && eggoConsumed && playerPosition.x >= zone.startX &&
                playerPosition.x <= zone.endX) {
                zone.activated = true;
                SetGate(entities, zone.leftGate, true);
                SetGate(entities, zone.rightGate, true);
                zone.currentWave = 1;
                zone.totalWaves = zone.bossZone
                                      ? 1
                                      : std::max(1, mBalance.normalWavesPerZone);
                SpawnZoneWave(entities, session.player, zoneID, zone);
            }
            if (zone.activated && !zone.cleared && zone.remainingEnemies == 0) {
                if (zone.currentWave < zone.totalWaves) {
                    ++zone.currentWave;
                    SpawnZoneWave(entities, session.player, zoneID, zone);
                } else {
                    zone.cleared = true;
                    SetGate(entities, zone.leftGate, false);
                    SetGate(entities, zone.rightGate, false);
                }
            }
        }
    }

    // AI-assisted: look for solid ground at the spawn location; elevated platforms
    // give Eleven room to move above the enemies.
    float FindEnemySpawnFloor(ECSEngine::EntityManager<Components...>& entities,
                              float centerX, float playerFeetY) {
        float floorY = playerFeetY;
        float nearestDistance = std::numeric_limits<float>::infinity();
        for (const auto& entity : entities) {
            const auto id = entity.GetID();
            const auto* collision = entities.template FindComponent<ECSEngine::CollisionComponent>(id);
            if (collision == nullptr || !collision->staticEntity || collision->oneWay ||
                collision->doesDamage ||
                !entities.template HasComponent<ECSEngine::LocationComponent>(id)) {
                continue;
            }
            const auto bounds = GetWorldBox(entities, id);
            if (centerX < bounds.topLeft.x || centerX >= bounds.topLeft.x + bounds.width) {
                continue;
            }
            const float distance = std::abs(bounds.topLeft.y - playerFeetY);
            if (distance < nearestDistance) {
                floorY = bounds.topLeft.y;
                nearestDistance = distance;
            }
        }
        return floorY;
    }

    void SpawnZoneWave(ECSEngine::EntityManager<Components...>& entities,
                       ECSEngine::EntityID playerID, ECSEngine::EntityID zoneID,
                       CombatZoneComponent& zone) {
        const int enemyCount = zone.bossZone
                                   ? 1
                                   : std::max(1, mBalance.normalEnemiesPerWave);
        float playerFeetY =
            entities.template GetComponent<ECSEngine::LocationComponent>(playerID).loc.y;
        if (entities.template HasComponent<ECSEngine::CollisionComponent>(playerID)) {
            const auto playerBox = GetWorldBox(entities, playerID);
            playerFeetY = playerBox.topLeft.y + playerBox.height;
        }
        const auto enemyCollisionBox = GetEnemyCollisionBox(zone.bossZone);
        const float zoneWidth = zone.endX - zone.startX;
        zone.remainingEnemies = enemyCount;
        for (int index = 0; index < enemyCount; ++index) {
            const float enemyCenter =
                zone.startX + zoneWidth * static_cast<float>(index + 1) /
                                  static_cast<float>(enemyCount + 1);
            const float x = enemyCenter - enemyCollisionBox.topLeft.x -
                            enemyCollisionBox.width * 0.5f;
            const float floorY = FindEnemySpawnFloor(entities, enemyCenter, playerFeetY);
            const float y = floorY - enemyCollisionBox.topLeft.y - enemyCollisionBox.height;
            CreateEnemy(entities, mAssets, mBalance, {x, y},
                        zone.zoneIndex, zoneID, zone.bossZone);
        }
    }

    void UpdateEnemyMovement(ECSEngine::EntityManager<Components...>& entities,
                             ECSEngine::EntityID playerID) {
        const auto playerPosition =
            entities.template GetComponent<ECSEngine::LocationComponent>(playerID).loc;
        // AI-assisted: aim at the player and enemy centers so sprite sizes do not shift the target.
        const auto playerBox = entities.template HasComponent<ECSEngine::CollisionComponent>(playerID)
                                   ? GetWorldBox(entities, playerID)
                                   : ECSEngine::Rect{playerPosition, 0.0f, 0.0f};
        const float playerCenterX = playerBox.topLeft.x + playerBox.width / 2.0f;
        std::vector<ECSEngine::EntityID> ids;
        for (const ECSEngine::Entity& entity : entities) {
            const auto id = entity.GetID();
            if (entities.IsValid(id) && entities.template HasComponent<EnemyComponent>(id)) {
                ids.push_back(id);
            }
        }
        for (const auto id : ids) {
            auto& enemy = entities.template GetComponent<EnemyComponent>(id);
            if (enemy.dead) {
                continue;
            }
            auto& movement = entities.template GetComponent<ECSEngine::MovementComponent>(id);
            const auto position =
                entities.template GetComponent<ECSEngine::LocationComponent>(id).loc;
            const auto enemyBox = entities.template HasComponent<ECSEngine::CollisionComponent>(id)
                                      ? GetWorldBox(entities, id)
                                      : ECSEngine::Rect{position, 0.0f, 0.0f};
            const float enemyCenterX = enemyBox.topLeft.x + enemyBox.width / 2.0f;
            const float distance = playerCenterX - enemyCenterX;
            const float horizontalDistance = std::abs(distance);
            const float pursuitRange =
                enemy.boss ? mBalance.bossPursuitRange : mBalance.normalEnemyPursuitRange;
            // Limit the last chase step so the enemy stops without crossing the target.
            movement.velocity.x = horizontalDistance < pursuitRange
                                      ? std::clamp(distance, -enemy.speed, enemy.speed)
                                      : 0.0f;
            if (enemy.attackCooldown > 0) {
                --enemy.attackCooldown;
            }
            if (movement.velocity.x != 0.0f &&
                entities.template HasComponent<ECSEngine::SpriteComponent>(id)) {
                entities.template GetComponent<ECSEngine::SpriteComponent>(id).flipHorizontal =
                    movement.velocity.x < 0.0f;
            }
            if (!enemy.boss) {
                continue;
            }
            if (!entities.template HasComponent<ECSEngine::AnimationComponent>(id)) {
                continue;
            }
            auto& animation =
                entities.template GetComponent<ECSEngine::AnimationComponent>(id);
            const bool withinAttackHeight =
                playerBox.topLeft.y < enemyBox.topLeft.y + enemyBox.height &&
                enemyBox.topLeft.y < playerBox.topLeft.y + playerBox.height;
            if (enemy.attacking && animation.finished) {
                enemy.attacking = false;
                SetEnemyAnimation(entities, id, mAssets.bossIdleFrames, true);
            } else if (!enemy.attacking && horizontalDistance < 200.0f && withinAttackHeight &&
                       enemy.attackCooldown == 0) {
                enemy.attacking = true;
                enemy.attackCooldown = 90;
                SetEnemyAnimation(entities, id, mAssets.bossAttackFrames, false, true);
            }
        }
    }

    void UpdateProjectiles(ECSEngine::EntityManager<Components...>& entities,
                           GameSessionComponent& session) {
        std::vector<ECSEngine::EntityID> ids;
        for (const ECSEngine::Entity& entity : entities) {
            const auto id = entity.GetID();
            if (entities.IsValid(id) && entities.template HasComponent<ProjectileComponent>(id)) {
                ids.push_back(id);
            }
        }

        struct Hit {
            ECSEngine::EntityID projectile;
            ECSEngine::EntityID enemy;
            ECSEngine::Point2D position;
        };
        std::vector<Hit> hits;
        std::vector<ECSEngine::EntityID> expired;
        std::vector<ECSEngine::EntityID> defeated;

        for (const auto projectileID : ids) {
            if (!entities.IsValid(projectileID)) {
                continue;
            }
            auto& projectile =
                entities.template GetComponent<ProjectileComponent>(projectileID);
            --projectile.lifetime;
            if (projectile.lifetime <= 0) {
                expired.push_back(projectileID);
                continue;
            }
            const auto& location =
                entities.template GetComponent<ECSEngine::LocationComponent>(projectileID);
            const auto& sprite =
                entities.template GetComponent<ECSEngine::SpriteComponent>(projectileID);
            const ECSEngine::Rect projectileBox{
                location.loc, sprite.bounds.width, sprite.bounds.height};

            bool blockedByWall = false;
            for (const ECSEngine::Entity& entity : entities) {
                const auto wallID = entity.GetID();
                if (!entities.IsValid(wallID) || wallID == projectileID ||
                    !entities.template HasComponent<ECSEngine::CollisionComponent>(wallID) ||
                    !entities.template HasComponent<ECSEngine::LocationComponent>(wallID)) {
                    continue;
                }
                const auto& wallCollision =
                    entities.template GetComponent<ECSEngine::CollisionComponent>(wallID);
                if (wallCollision.staticEntity &&
                    Overlaps(projectileBox, GetWorldBox(entities, wallID))) {
                    blockedByWall = true;
                    break;
                }
            }
            if (blockedByWall) {
                expired.push_back(projectileID);
                continue;
            }

            for (const ECSEngine::Entity& entity : entities) {
                const auto enemyID = entity.GetID();
                if (!entities.IsValid(enemyID) ||
                    !entities.template HasComponent<EnemyComponent>(enemyID) ||
                    !entities.template HasComponent<ECSEngine::CollisionComponent>(enemyID)) {
                    continue;
                }
                auto& enemy = entities.template GetComponent<EnemyComponent>(enemyID);
                if (enemy.dead || enemy.health <= 0 ||
                    !Overlaps(projectileBox, GetWorldBox(entities, enemyID))) {
                    continue;
                }
                enemy.health -= projectile.damage;
                hits.push_back({projectileID, enemyID, location.loc});
                if (enemy.health <= 0) {
                    defeated.push_back(enemyID);
                }
                expired.push_back(projectileID);
                break;
            }
        }

        for (const auto enemyID : defeated) {
            if (!entities.IsValid(enemyID)) {
                continue;
            }
            auto& enemy = entities.template GetComponent<EnemyComponent>(enemyID);
            enemy.dead = true;
            enemy.deathLifetime = static_cast<int>(mAssets.enemyDeathFrames.size()) * 6;
            if (enemy.zoneEntity != kNoZone && entities.IsValid(enemy.zoneEntity) &&
                entities.template HasComponent<CombatZoneComponent>(enemy.zoneEntity)) {
                auto& zone =
                    entities.template GetComponent<CombatZoneComponent>(enemy.zoneEntity);
                zone.remainingEnemies = std::max(0, zone.remainingEnemies - 1);
            }
            auto& movement =
                entities.template GetComponent<ECSEngine::MovementComponent>(enemyID);
            movement.velocity = {0.0f, 0.0f};
            if (entities.template HasComponent<ECSEngine::CollisionComponent>(enemyID)) {
                entities.template RemoveComponent<ECSEngine::CollisionComponent>(enemyID);
            }
            if (!enemy.boss) {
                if (entities.template HasComponent<ECSEngine::AnimationComponent>(enemyID)) {
                    SetEnemyAnimation(entities, enemyID, mAssets.enemyDeathFrames, false, true);
                }
            }
        }
        for (const auto projectileID : expired) {
            if (entities.IsValid(projectileID)) {
                entities.RemoveEntity(projectileID);
            }
        }
        for (const auto& hit : hits) {
            CreateImpactParticles(entities, mAssets, hit.position);
        }

        DamagePlayerOnContact(entities, session.player);
    }

    void UpdateDeadEnemies(ECSEngine::EntityManager<Components...>& entities) {
        std::vector<ECSEngine::EntityID> expired;
        for (const ECSEngine::Entity& entity : entities) {
            const auto id = entity.GetID();
            if (!entities.IsValid(id) ||
                !entities.template HasComponent<EnemyComponent>(id)) {
                continue;
            }
            auto& enemy = entities.template GetComponent<EnemyComponent>(id);
            if (enemy.dead && --enemy.deathLifetime <= 0) {
                expired.push_back(id);
            }
        }
        for (const auto id : expired) {
            entities.RemoveEntity(id);
        }
    }

    void DamagePlayerOnContact(ECSEngine::EntityManager<Components...>& entities,
                               ECSEngine::EntityID playerID) {
        if (!entities.template HasComponent<ECSEngine::CollisionComponent>(playerID) ||
            !entities.template HasComponent<PlayerComponent>(playerID) ||
            !entities.template HasComponent<ECSEngine::InputComponent>(playerID)) {
            return;
        }
        auto& player = entities.template GetComponent<PlayerComponent>(playerID);
        const auto& input =
            entities.template GetComponent<ECSEngine::InputComponent>(playerID);
        if (player.invulnerabilityFrames > 0) {
            --player.invulnerabilityFrames;
            return;
        }
        if (input.lastDash >
            ECSEngine::kDashIntervalFrames - ECSEngine::kDashDurationFrames) {
            return;
        }
        const auto playerBox = GetWorldBox(entities, playerID);
        for (const ECSEngine::Entity& entity : entities) {
            const auto id = entity.GetID();
            if (!entities.IsValid(id) || !entities.template HasComponent<EnemyComponent>(id) ||
                !entities.template HasComponent<ECSEngine::CollisionComponent>(id) ||
                !Overlaps(playerBox, GetWorldBox(entities, id))) {
                continue;
            }
            player.health -= entities.template GetComponent<EnemyComponent>(id).damage;
            player.invulnerabilityFrames = 60;
            player.damageAnimationFrames = 12;
            player.attacking = false;
            SetAnimation(entities, playerID, mAssets, AnimationState::TakingDamage, true);
            if (player.health <= 0) {
                player.health = 5;
                entities.template GetComponent<ECSEngine::LocationComponent>(playerID).loc =
                    {700.0f, 520.0f};
                entities.template GetComponent<ECSEngine::MovementComponent>(playerID).velocity =
                    {0.0f, 0.0f};
            }
            break;
        }
    }

    void UpdatePlayerDamage(ECSEngine::EntityManager<Components...>& entities,
                            ECSEngine::EntityID playerID) {
        auto& player = entities.template GetComponent<PlayerComponent>(playerID);
        if (player.invulnerabilityFrames == 0 &&
            entities.template HasComponent<ECSEngine::SpriteComponent>(playerID)) {
            entities.template GetComponent<ECSEngine::SpriteComponent>(playerID).tint =
                sf::Color::White;
        } else if (entities.template HasComponent<ECSEngine::SpriteComponent>(playerID)) {
            const auto blink = player.invulnerabilityFrames % 8 < 4;
            entities.template GetComponent<ECSEngine::SpriteComponent>(playerID).tint =
                blink ? sf::Color::White : sf::Color(120, 170, 255, 210);
        }
    }

    void UpdateParticles(ECSEngine::EntityManager<Components...>& entities) {
        std::vector<ECSEngine::EntityID> expired;
        for (const ECSEngine::Entity& entity : entities) {
            const auto id = entity.GetID();
            if (!entities.IsValid(id) || !entities.template HasComponent<ParticleComponent>(id)) {
                continue;
            }
            auto& particle = entities.template GetComponent<ParticleComponent>(id);
            --particle.lifetime;
            if (particle.lifetime <= 0) {
                expired.push_back(id);
                continue;
            }
            if (entities.template HasComponent<ECSEngine::SpriteComponent>(id)) {
                auto& sprite = entities.template GetComponent<ECSEngine::SpriteComponent>(id);
                auto tint = particle.tint;
                tint.a = static_cast<std::uint8_t>(255 * particle.lifetime / 18);
                sprite.tint = tint;
            }
        }
        for (const auto id : expired) {
            entities.RemoveEntity(id);
        }
    }

    void UpdateSpores(ECSEngine::EntityManager<Components...>& entities, int playFrames) {
        for (const ECSEngine::Entity& entity : entities) {
            const auto id = entity.GetID();
            if (!entities.IsValid(id) ||
                !entities.template HasComponent<SporeComponent>(id) ||
                !entities.template HasComponent<ECSEngine::LocationComponent>(id)) {
                continue;
            }
            auto& spore = entities.template GetComponent<SporeComponent>(id);
            auto& location =
                entities.template GetComponent<ECSEngine::LocationComponent>(id);
            if (--spore.lifetime <= 0) {
                spore.lifetime = spore.maxLifetime;
                spore.baseY = 80.0f + std::fmod(spore.phase * 137.0f, 600.0f);
            }
            location.loc.x += spore.drift;
            if (location.loc.x > 4700.0f) {
                location.loc.x = -100.0f;
            } else if (location.loc.x < -100.0f) {
                location.loc.x = 4700.0f;
            }
            location.loc.y = spore.baseY +
                std::sin(static_cast<float>(playFrames) * 0.025f + spore.phase) * 14.0f;
            if (entities.template HasComponent<ECSEngine::SpriteComponent>(id)) {
                auto& sprite = entities.template GetComponent<ECSEngine::SpriteComponent>(id);
                auto tint = sf::Color::White;
                tint.a = static_cast<std::uint8_t>(
                    60 + static_cast<int>(75.0f *
                    (0.5f + 0.5f * std::sin(static_cast<float>(playFrames) * 0.04f +
                                             spore.phase))));
                sprite.tint = tint;
            }
        }
    }

    void UpdatePortalAvailability(ECSEngine::EntityManager<Components...>& entities,
                                  const GameSessionComponent& session,
                                  ECSEngine::SoundManager& sounds) {
        if (!entities.IsValid(session.portal) ||
            !entities.template HasComponent<PortalComponent>(session.portal)) {
            return;
        }
        bool allZonesCleared = true;
        bool hasBossZone = false;
        for (const ECSEngine::Entity& entity : entities) {
            const auto id = entity.GetID();
            if (!entities.IsValid(id) ||
                !entities.template HasComponent<CombatZoneComponent>(id)) {
                continue;
            }
            const auto& zone =
                entities.template GetComponent<CombatZoneComponent>(id);
            allZonesCleared = allZonesCleared && zone.cleared;
            hasBossZone = hasBossZone || zone.bossZone;
        }
        const bool active = allZonesCleared && hasBossZone &&
                            session.communicationEstablished;
        auto& portal = entities.template GetComponent<PortalComponent>(session.portal);
        if (portal.active == active) {
            return;
        }
        portal.active = active;
        if (active) {
            sounds.GetSound("nearportal").play();
        }
        auto& sprite =
            entities.template GetComponent<ECSEngine::SpriteComponent>(session.portal);
        sprite.tint = active ? sf::Color::White : sf::Color(255, 255, 255, 100);
        auto& animation =
            entities.template GetComponent<ECSEngine::AnimationComponent>(session.portal);
        animation.playing = active;
        animation.loop = true;
        animation.currentFrame = 0;
        animation.frameTicks = 0;
    }

    void UpdatePortalInteraction(ECSEngine::EntityManager<Components...>& entities,
                                 const GameSessionComponent& session) {
        if (!entities.IsValid(session.portal) ||
            !entities.template HasComponent<PortalComponent>(session.portal) ||
            !entities.template HasComponent<ECSEngine::InputComponent>(session.player)) {
            return;
        }
        const auto& portal = entities.template GetComponent<PortalComponent>(session.portal);
        if (!portal.active || !session.communicationEstablished) {
            return;
        }
        const auto& input = entities.template GetComponent<ECSEngine::InputComponent>(session.player);
        if (!Pressed(input, ECSEngine::Key::E)) {
            return;
        }
        const auto playerPosition =
            entities.template GetComponent<ECSEngine::LocationComponent>(session.player).loc;
        const auto portalPosition =
            entities.template GetComponent<ECSEngine::LocationComponent>(session.portal).loc;
        if (std::abs(playerPosition.x - portalPosition.x) < 140.0f &&
            std::abs(playerPosition.y - portalPosition.y) < 160.0f) {
            const auto sceneID = FindSceneEntity(entities);
            if (sceneID != ECSEngine::EntityManager<Components...>::kNullComponent) {
                entities.template GetComponent<ECSEngine::SceneComponent>(sceneID).mode =
                    ECSEngine::SceneMode::Won;
            }
        }
    }

    GameAssets mAssets;
    GameBalance mBalance;
};

template <typename... Components>
class OverlaySystem : public ECSEngine::System<Components...> {
public:
    const std::string& GetName() const override {
        static const std::string name("OverlaySystem");
        return name;
    }

    ECSEngine::tSystemReturn Run(ECSEngine::EngineView<Components...>*,
                                 ECSEngine::SceneView<Components...>* sceneView) override {
        auto& entities = sceneView->GetEntityManager();
        const auto sceneID = FindSceneEntity(entities);
        if (sceneID == ECSEngine::EntityManager<Components...>::kNullComponent) {
            return ECSEngine::kContinue;
        }
        // AI-assisted: lay out the HUD in the same fixed view as the game world.
        auto& windowManager = sceneView->GetWindowManager();
        auto window = windowManager.GetWindow();
        const auto bounds = windowManager.GetWindowBounds();
        const auto& scene = entities.template GetComponent<ECSEngine::SceneComponent>(sceneID);
        const auto& session =
            entities.template GetComponent<GameSessionComponent>(sceneID);

        if (scene.mode == ECSEngine::SceneMode::Won) {
            sf::RectangleShape shade({bounds.width, bounds.height});
            shade.setFillColor(sf::Color(5, 7, 24, 185));
            window->draw(shade);
            DrawCentered(*window, "RIFT STABLE", bounds.width, bounds.height / 2.0f - 42.0f, 4,
                         sf::Color(185, 143, 255));
            DrawCentered(*window, "YOU ESCAPED", bounds.width, bounds.height / 2.0f + 26.0f, 2,
                         sf::Color::White);
            DrawCentered(*window, "ENTER FOR MENU", bounds.width, bounds.height / 2.0f + 58.0f, 1,
                         sf::Color(130, 205, 255));
        } else if (scene.mode == ECSEngine::SceneMode::Playing) {
            DrawText(*window, "WASD ARROWS MOVE  SPACE JUMP  DOWN DROP", 16.0f, 14.0f, 1,
                     sf::Color(220, 230, 255));
            DrawText(*window, "F POWER  C DASH  E PORTAL  P OR ESC TO PAUSE", 16.0f, 32.0f, 1,
                     sf::Color(170, 190, 225));
            const int elapsedSeconds = session.playFrames / 60;
            std::ostringstream elapsedTime;
            elapsedTime << "TIME " << std::setfill('0') << std::setw(2)
                        << elapsedSeconds / 60 << ':' << std::setw(2)
                        << elapsedSeconds % 60;
            DrawText(*window, elapsedTime.str(), bounds.width - 88.0f,
                     14.0f, 1.0f, sf::Color(220, 230, 255));
            if (entities.IsValid(session.player) &&
                entities.template HasComponent<PlayerComponent>(session.player)) {
                const auto& player =
                    entities.template GetComponent<PlayerComponent>(session.player);
                DrawText(*window, player.hasPowers ? "POWER READY" : "POWER LOCKED",
                         16.0f, 58.0f, 1,
                         player.hasPowers ? sf::Color(130, 205, 255)
                                          : sf::Color(190, 190, 205));
                DrawText(*window, "HEALTH", 16.0f, 78.0f, 1, sf::Color::White);
                for (int index = 0; index < player.health; ++index) {
                    sf::RectangleShape health({10.0f, 8.0f});
                    health.setPosition({90.0f + static_cast<float>(index) * 14.0f, 78.0f});
                    health.setFillColor(sf::Color(110, 178, 255));
                    window->draw(health);
                }
            }
            if (entities.IsValid(session.portal) &&
                entities.template HasComponent<PortalComponent>(session.portal)) {
                DrawText(*window,
                         entities.template GetComponent<PortalComponent>(session.portal).active
                             ? "RIFT OPEN"
                             : "RIFT SEALED",
                         16.0f, 98.0f, 1, sf::Color(185, 143, 255));
            }
            const auto playerPosition =
                entities.IsValid(session.player) &&
                        entities.template HasComponent<ECSEngine::LocationComponent>(session.player)
                    ? entities.template GetComponent<ECSEngine::LocationComponent>(session.player).loc
                    : ECSEngine::Point2D{};
            for (const ECSEngine::Entity& entity : entities) {
                const auto id = entity.GetID();
                if (!entities.IsValid(id) ||
                    !entities.template HasComponent<CombatZoneComponent>(id)) {
                    continue;
                }
                const auto& zone =
                    entities.template GetComponent<CombatZoneComponent>(id);
                if (!zone.activated || zone.cleared ||
                    playerPosition.x < zone.startX || playerPosition.x > zone.endX) {
                    continue;
                }
                std::ostringstream waveText;
                waveText << "WAVE " << zone.currentWave << '/' << zone.totalWaves;
                DrawText(*window, waveText.str(), bounds.width - 88.0f,
                         32.0f, 1.0f, sf::Color(220, 130, 255));
                break;
            }
            DrawText(*window,
                     session.communicationEstablished ? "COMMS ESTABLISHED"
                                                      : "FIND THE WALKIE TALKIE",
                     16.0f, 118.0f, 1,
                     session.communicationEstablished ? sf::Color(160, 220, 255)
                                                      : sf::Color(190, 170, 205));
            if (session.compassCollected) {
                DrawText(*window, "COMPASS FOUND", 16.0f, 138.0f, 1,
                         sf::Color(220, 185, 125));
            }
            for (const ECSEngine::Entity& entity : entities) {
                const auto id = entity.GetID();
                if (!entities.IsValid(id) ||
                    !entities.template HasComponent<EnemyComponent>(id)) {
                    continue;
                }
                const auto& enemy = entities.template GetComponent<EnemyComponent>(id);
                if (!enemy.boss || enemy.dead || enemy.maxHealth <= 0) {
                    continue;
                }
                constexpr float barWidth = 240.0f;
                const float fillWidth = barWidth *
                    static_cast<float>(enemy.health) / static_cast<float>(enemy.maxHealth);
                DrawCentered(*window, "VECNA", bounds.width, 14.0f, 1,
                             sf::Color(220, 110, 190));
                sf::RectangleShape background({barWidth, 12.0f});
                background.setPosition({
                    (bounds.width - barWidth) / 2.0f, 28.0f});
                background.setFillColor(sf::Color(65, 20, 38));
                window->draw(background);
                sf::RectangleShape health({fillWidth, 12.0f});
                health.setPosition(background.getPosition());
                health.setFillColor(sf::Color(205, 56, 103));
                window->draw(health);
                break;
            }

            std::string_view storyText =
                "ELEVEN WAKES IN THE UPSIDE DOWN FIND THE EGGOS";
            if (entities.IsValid(session.portal) &&
                entities.template HasComponent<PortalComponent>(session.portal) &&
                entities.template GetComponent<PortalComponent>(session.portal).active) {
                storyText = "VECNA FALLS THE RIFT OPENS REACH THE PORTAL";
            } else if (session.communicationEstablished) {
                storyText = "HOPPER CALLS DEFEAT VECNA AND REACH THE RIFT";
            } else if (entities.IsValid(session.player) &&
                       entities.template HasComponent<PlayerComponent>(session.player) &&
                       entities.template GetComponent<PlayerComponent>(session.player).hasPowers) {
                storyText = "THE EGGOS RESTORE HER POWERS DEMOGORGONS CLOSE IN";
            }
            const float panelY = bounds.height - 58.0f;
            sf::RectangleShape storyPanel(
                {bounds.width - 32.0f, 54.0f});
            storyPanel.setPosition({16.0f, panelY});
            storyPanel.setFillColor(sf::Color(5, 7, 24, 225));
            storyPanel.setOutlineThickness(1.0f);
            storyPanel.setOutlineColor(sf::Color(100, 72, 150));
            window->draw(storyPanel);
            DrawText(*window, "STORY", 28.0f, panelY + 7.0f, 1.0f,
                     sf::Color(177, 108, 255));
            DrawCentered(*window, storyText, bounds.width, panelY + 25.0f, 2.0f,
                         sf::Color(235, 239, 255));
        }
        return ECSEngine::kContinue;
    }

public:
    static std::array<std::uint8_t, 7> Glyph(char character) {
        switch (character) {
            case 'A': return {14, 17, 17, 31, 17, 17, 17};
            case 'B': return {30, 17, 17, 30, 17, 17, 30};
            case 'C': return {14, 17, 16, 16, 16, 17, 14};
            case 'D': return {30, 17, 17, 17, 17, 17, 30};
            case 'E': return {31, 16, 16, 30, 16, 16, 31};
            case 'F': return {31, 16, 16, 30, 16, 16, 16};
            case 'G': return {14, 17, 16, 23, 17, 17, 15};
            case 'H': return {17, 17, 17, 31, 17, 17, 17};
            case 'I': return {14, 4, 4, 4, 4, 4, 14};
            case 'J': return {7, 2, 2, 2, 18, 18, 12};
            case 'K': return {17, 18, 20, 24, 20, 18, 17};
            case 'L': return {16, 16, 16, 16, 16, 16, 31};
            case 'M': return {17, 27, 21, 21, 17, 17, 17};
            case 'N': return {17, 25, 21, 19, 17, 17, 17};
            case 'O': return {14, 17, 17, 17, 17, 17, 14};
            case 'P': return {30, 17, 17, 30, 16, 16, 16};
            case 'Q': return {14, 17, 17, 17, 21, 18, 13};
            case 'R': return {30, 17, 17, 30, 20, 18, 17};
            case 'S': return {15, 16, 16, 14, 1, 1, 30};
            case 'T': return {31, 4, 4, 4, 4, 4, 4};
            case 'U': return {17, 17, 17, 17, 17, 17, 14};
            case 'V': return {17, 17, 17, 17, 17, 10, 4};
            case 'W': return {17, 17, 17, 21, 21, 21, 10};
            case 'X': return {17, 17, 10, 4, 10, 17, 17};
            case 'Y': return {17, 17, 10, 4, 4, 4, 4};
            case 'Z': return {31, 1, 2, 4, 8, 16, 31};
            default: return {};
        }
    }

    static void DrawText(sf::RenderWindow& window, std::string_view text,
                         float x, float y, float scale, sf::Color color) {
        float cursor = x;
        for (const char character : text) {
            const auto glyph = Glyph(character);
            for (std::size_t row = 0; row < glyph.size(); ++row) {
                for (std::size_t column = 0; column < 5; ++column) {
                    if ((glyph[row] & (1u << (4u - static_cast<unsigned int>(column)))) == 0) {
                        continue;
                    }
                    sf::RectangleShape pixel({scale, scale});
                    pixel.setPosition({cursor + static_cast<float>(column) * scale,
                                       y + static_cast<float>(row) * scale});
                    pixel.setFillColor(color);
                    window.draw(pixel);
                }
            }
            cursor += 6.0f * scale;
        }
    }

    static void DrawCentered(sf::RenderWindow& window, std::string_view text,
                             float width, float y, float scale, sf::Color color) {
        const float textWidth = static_cast<float>(text.size()) * 6.0f * scale;
        DrawText(window, text, (width - textWidth) / 2.0f, y, scale, color);
    }
};

template <typename... Components>
class StartMenuSystem : public ECSEngine::System<Components...> {
public:
    using StartAction = std::function<void(ECSEngine::EngineView<Components...>*)>;

    explicit StartMenuSystem(StartAction startGame) : mStartGame(std::move(startGame)) {}

    const std::string& GetName() const override {
        static const std::string name("StartMenuSystem");
        return name;
    }

    ECSEngine::tSystemReturn Run(ECSEngine::EngineView<Components...>* engine,
                                 ECSEngine::SceneView<Components...>* scene) override {
        auto& entities = scene->GetEntityManager();
        for (const auto& entity : entities) {
            const auto id = entity.GetID();
            if (entities.IsValid(id) &&
                entities.template HasComponent<ECSEngine::InputComponent>(id) &&
                Pressed(entities.template GetComponent<ECSEngine::InputComponent>(id),
                        ECSEngine::Key::Enter)) {
                mStartGame(engine);
                break;
            }
        }

        // AI-assisted: center the menu on the fixed game view.
        auto& windowManager = scene->GetWindowManager();
        auto window = windowManager.GetWindow();
        const auto bounds = windowManager.GetWindowBounds();
        OverlaySystem<Components...>::DrawCentered(
            *window, "THE", bounds.width, bounds.height / 2.0f - 126.0f, 4,
            sf::Color(220, 32, 42));
        OverlaySystem<Components...>::DrawCentered(
            *window, "UPSIDE DOWN", bounds.width, bounds.height / 2.0f - 78.0f, 4,
            sf::Color(220, 32, 42));
        OverlaySystem<Components...>::DrawCentered(
            *window, "PRESS ENTER", bounds.width, bounds.height / 2.0f - 18.0f, 3,
            sf::Color::White);
        OverlaySystem<Components...>::DrawCentered(
            *window, "MOVE AND JUMP TO FIND THE RIFT", bounds.width,
            bounds.height / 2.0f + 36.0f, 1, sf::Color(130, 205, 255));
        return ECSEngine::kContinue;
    }

private:
    StartAction mStartGame;
};

template <typename... Components>
class PauseSystem : public ECSEngine::System<Components...> {
public:
    const std::string& GetName() const override {
        static const std::string name("PauseSystem");
        return name;
    }

    ECSEngine::tSystemReturn Run(ECSEngine::EngineView<Components...>* engine,
                                 ECSEngine::SceneView<Components...>* scene) override {
        auto& entities = scene->GetEntityManager();
        for (const auto& entity : entities) {
            const auto id = entity.GetID();
            if (entities.IsValid(id) &&
                entities.template HasComponent<ECSEngine::InputComponent>(id) &&
                PausePressed(entities.template GetComponent<ECSEngine::InputComponent>(id))) {
                engine->RemoveCurrentScene();
                break;
            }
        }

        // AI-assisted: center the pause screen on the fixed game view.
        auto& windowManager = scene->GetWindowManager();
        auto window = windowManager.GetWindow();
        const auto bounds = windowManager.GetWindowBounds();
        OverlaySystem<Components...>::DrawCentered(
            *window, "PAUSED", bounds.width, bounds.height / 2.0f - 36.0f, 4,
            sf::Color::White);
        OverlaySystem<Components...>::DrawCentered(
            *window, "P OR ESC TO RESUME", bounds.width, bounds.height / 2.0f + 30.0f, 2,
            sf::Color(130, 205, 255));
        return ECSEngine::kContinue;
    }
};

}  // namespace Game
