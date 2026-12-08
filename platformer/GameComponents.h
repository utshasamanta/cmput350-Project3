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

inline constexpr int kNormalEnemyHitsToDefeat = 2;
inline constexpr int kBossHitsToDefeat = 10;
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
    bool boss{false};
};

struct ProjectileComponent {
    int direction{1};
    int damage{1};
    int lifetime{kProjectileLifetimeFrames};
};

struct CollectibleComponent {
    bool unlocksPowers{false};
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
};

struct PortalComponent {
    bool active{false};
};

struct ParticleComponent {
    int lifetime{20};
    sf::Color tint{sf::Color::White};
};

struct GameSessionComponent {
    ECSEngine::EntityID player{0};
    ECSEngine::EntityID powerSnack{0};
    ECSEngine::EntityID portal{0};
    int playFrames{0};
    bool initialWaveSpawned{false};
};

struct GameAssets {
    std::array<ECSEngine::SpriteID, 1> idleFrames{};
    std::array<ECSEngine::SpriteID, 4> runningFrames{};
    std::array<ECSEngine::SpriteID, 2> jumpingFrames{};
    std::array<ECSEngine::SpriteID, 4> attackFrames{};
    std::array<ECSEngine::SpriteID, 2> damageFrames{};
    std::array<ECSEngine::SpriteID, 6> projectileFrames{};
    ECSEngine::SpriteID enemySprite{0};
    ECSEngine::SpriteID bossSprite{0};
    ECSEngine::SpriteID snackSprite{0};
    ECSEngine::SpriteID portalSprite{0};
    ECSEngine::ShaderID projectileShader{ECSEngine::kNoShader};
    ECSEngine::ShaderID portalShader{ECSEngine::kNoShader};
};

struct GameBalance {
    int normalEnemyHits{kNormalEnemyHitsToDefeat};
    int bossHits{kBossHitsToDefeat};
    int attackCooldownFrames{kAttackCooldownFrames};
    int projectileLifetimeFrames{kProjectileLifetimeFrames};
};

}  // namespace Game
