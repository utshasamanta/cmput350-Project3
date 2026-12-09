#pragma once

#include "Entity.h"
#include <SFML/Graphics/Color.hpp>

namespace Game {

enum class CollectibleKind {
    PowerCore, WalkieTalkie, FirstAid, Compass, PortalWalkieTalkie
};

struct CollectibleComponent {
    CollectibleKind kind{CollectibleKind::PowerCore};
    float baseY{0};
    float phase{0};
};

struct GateComponent {
    bool closed{false};
};

struct CombatZoneComponent {
    float startX{0};
    float endX{0};
    ECSEngine::EntityID leftGate{0};
    ECSEngine::EntityID rightGate{0};
    int zoneIndex{0};
    int remainingEnemies{0};
    bool activated{false};
    bool cleared{false};
    bool bossZone{false};
    int currentWave{0};
    int totalWaves{0};
    int enemyCount{3};
    int waveCount{1};
};

struct PortalComponent {
    bool active{false};
};

struct ParticleComponent {
    int lifetime{20};
    sf::Color tint{sf::Color::White};
};

struct SporeComponent {
    float phase{0};
    float drift{0};
    float baseY{0};
    int lifetime{0};
    int maxLifetime{0};
};

struct GrabberComponent {
    float topY{564.0f};
    float bottomY{684.0f};
    float speed{2.0f};
    int direction{-1};
    int pullFrames{0};
};

}  // namespace Game
