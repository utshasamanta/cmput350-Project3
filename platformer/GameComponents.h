#pragma once

#include <array>
#include <cstddef>
#include <limits>

#include <SFML/Graphics/Color.hpp>

#include "MathUtil.h"
#include "AnimationComponent.h"
#include "SceneComponent.h"
#include "ShaderManager.h"
#include "SpriteManager.h"

namespace Game {

inline constexpr int kNormalEnemyHitsToDefeat = 3;
inline constexpr int kBossHitsToDefeat = 20;
inline constexpr int kAttackCooldownFrames = 30;
inline constexpr int kProjectileLifetimeFrames = 90;
inline constexpr int kAnimationTicksPerFrame = 5;
inline constexpr ECSEngine::EntityID kNoZone = std::numeric_limits<ECSEngine::EntityID>::max();

enum class AnimationState { Idle, Running, Jumping, Attacking, TakingDamage };

struct PlayerComponent {
    int facing{1};
    int health{5};
    int attackCooldown{0};
    int invulnerabilityFrames{0};
    int damageAnimationFrames{0};
    bool hasPowers{false};
    bool attacking{false};
    bool projectileSpawned{false};
    AnimationState animationState{AnimationState::Idle};
};

struct EnemyComponent {
    int health{kNormalEnemyHitsToDefeat};
    int maxHealth{kNormalEnemyHitsToDefeat};
    int damage{1};
    int zoneIndex{-1};
    ECSEngine::EntityID zoneEntity{kNoZone};
    float speed{1.5f};
    int attackCooldown{0};
    int deathLifetime{30};
    bool boss{false};
    bool attacking{false};
    bool dead{false};
};

struct ProjectileComponent {
    int direction{1};
    int damage{1};
    int lifetime{kProjectileLifetimeFrames};
};

enum class CollectibleKind { PowerCore, WalkieTalkie, FirstAid, Compass };

struct CollectibleComponent {
    CollectibleKind kind{CollectibleKind::PowerCore};
    float baseY{0.0f};
    float phase{0.0f};
};

struct GateComponent {
    bool closed{false};
};

struct CombatZoneComponent {
    float startX{0.0f};
    float endX{0.0f};
    ECSEngine::EntityID leftGate{0};
    ECSEngine::EntityID rightGate{0};
    int zoneIndex{0};
    int remainingEnemies{0};
    bool activated{false};
    bool cleared{false};
    bool bossZone{false};
    int currentWave{0};
    int totalWaves{0};
};

struct PortalComponent {
    bool active{false};
};

struct ParticleComponent {
    int lifetime{20};
    sf::Color tint{sf::Color::White};
};

struct SporeComponent {
    float phase{0.0f};
    float drift{0.0f};
    float baseY{0.0f};
    int lifetime{0};
    int maxLifetime{0};
};

struct GameSessionComponent {
    ECSEngine::EntityID player{0};
    ECSEngine::EntityID powerSnack{0};
    ECSEngine::EntityID portal{0};
    int playFrames{0};
    bool communicationEstablished{false};
    bool compassCollected{false};
    // AI-assisted: remember the map's lower edge and the starting camera view.
    float fallRespawnY{std::numeric_limits<float>::infinity()};
    ECSEngine::EntityID camera{std::numeric_limits<ECSEngine::EntityID>::max()};
    ECSEngine::Point2D cameraStart{};
};

struct GameAssets {
    std::array<ECSEngine::SpriteID, 4> idleFrames{};
    std::array<ECSEngine::SpriteID, 6> runningFrames{};
    std::array<ECSEngine::SpriteID, 4> jumpingFrames{};
    std::array<ECSEngine::SpriteID, 5> attackFrames{};
    std::array<ECSEngine::SpriteID, 4> damageFrames{};
    std::array<ECSEngine::SpriteID, 6> projectileFrames{};
    std::array<ECSEngine::SpriteID, 6> impactFrames{};
    std::array<ECSEngine::SpriteID, 6> enemyRunFrames{};
    std::array<ECSEngine::SpriteID, 5> enemyDeathFrames{};
    std::array<ECSEngine::SpriteID, 4> bossIdleFrames{};
    std::array<ECSEngine::SpriteID, 5> bossAttackFrames{};
    std::array<ECSEngine::SpriteID, 8> portalFrames{};
    std::array<ECSEngine::SpriteID, 3> backgroundLayers{};
    std::array<ECSEngine::SpriteID, 3> vineSprites{};
    ECSEngine::SpriteID powerCoreSprite{0};
    ECSEngine::SpriteID walkieTalkieSprite{0};
    ECSEngine::SpriteID firstAidSprite{0};
    ECSEngine::SpriteID compassSprite{0};
    ECSEngine::SpriteID sporeSprite{0};
    ECSEngine::SpriteID groundSprite{0};
    ECSEngine::SpriteID platformSprite{0};
    ECSEngine::SpriteID gateSprite{0};
    ECSEngine::ShaderID projectileShader{ECSEngine::kNoShader};
    ECSEngine::ShaderID portalShader{ECSEngine::kNoShader};
};

struct GameBalance {
    int normalEnemyHits{kNormalEnemyHitsToDefeat};
    int bossHits{kBossHitsToDefeat};
    int attackCooldownFrames{kAttackCooldownFrames};
    int projectileLifetimeFrames{kProjectileLifetimeFrames};
    int normalEnemiesPerWave{3};
    int normalWavesPerZone{3};
    float normalEnemySpeed{1.8f};
    float bossSpeed{2.9f};
    float normalEnemyPursuitRange{560.0f};
    float bossPursuitRange{900.0f};
    int bossContactDamage{2};
};

}  // namespace Game
