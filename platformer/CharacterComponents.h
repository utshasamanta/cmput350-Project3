#pragma once
#include <limits>

#include "Entity.h"

namespace Game {

inline constexpr int kNormalEnemyHitsToDefeat = 3;
inline constexpr int kBossHitsToDefeat = 20;
inline constexpr int kAttackCooldownFrames = 30;
inline constexpr int kProjectileLifetimeFrames = 90;
inline constexpr int kAnimationTicksPerFrame = 5;
inline constexpr ECSEngine::EntityID kNoZone = std::numeric_limits<ECSEngine::EntityID>::max();

enum class AnimationState { Idle, Running, Jumping, Attacking, TakingDamage };

struct PlayerComponent {
    int facing{1}; int health{5}; int attackCooldown{0}; int invulnerabilityFrames{0};
    int damageAnimationFrames{0}; bool hasPowers{false}; bool attacking{false};
    bool projectileSpawned{false}; AnimationState animationState{AnimationState::Idle};
};

struct EnemyComponent {
    int health{kNormalEnemyHitsToDefeat}; int maxHealth{kNormalEnemyHitsToDefeat};
    int damage{1}; int zoneIndex{-1}; ECSEngine::EntityID zoneEntity{kNoZone};
    float speed{1.5f}; int attackCooldown{0}; int deathLifetime{30};
    bool boss{false}; bool attacking{false}; bool dead{false};
};

struct ProjectileComponent { int direction{1}; int damage{1}; int lifetime{kProjectileLifetimeFrames}; };

enum class VineState { Idle, Warning, Attacking, Recovering, Dead };

struct VineComponent {
    int health{2};
    int warningFrames{30};
    int attackFrameTicks{5};
    int recoveryFrames{90};
    float triggerRange{128.0f};
    VineState state{VineState::Idle};
    int framesLeft{0};
};

}  // namespace Game
