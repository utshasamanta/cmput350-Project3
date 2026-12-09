#pragma once

#include <array>
#include <limits>

#include "CharacterComponents.h"
#include "MathUtil.h"
#include "ShaderManager.h"
#include "SpriteManager.h"


namespace Game {

struct GameSessionComponent {
    ECSEngine::EntityID player{0}; ECSEngine::EntityID powerSnack{0}; ECSEngine::EntityID portal{0};
    int playFrames{0}; bool communicationEstablished{false}; bool compassCollected{false};
    bool walkieSpawned{false}; bool walkieCollected{false};
    float fallRespawnY{std::numeric_limits<float>::infinity()};
    ECSEngine::EntityID camera{std::numeric_limits<ECSEngine::EntityID>::max()};
    ECSEngine::Point2D cameraStart{};
};

struct GameAssets {
    std::array<ECSEngine::SpriteID, 4> idleFrames{}, jumpingFrames{}, damageFrames{}, bossIdleFrames{};
    std::array<ECSEngine::SpriteID, 6> runningFrames{}, projectileFrames{}, impactFrames{}, enemyRunFrames{};
    std::array<ECSEngine::SpriteID, 5> attackFrames{}, enemyDeathFrames{}, bossAttackFrames{};
    std::array<ECSEngine::SpriteID, 8> portalFrames{};
    std::array<ECSEngine::SpriteID, 3> backgroundLayers{}, vineSprites{};
    std::array<ECSEngine::SpriteID, 4> vineIdleFrames{};
    std::array<ECSEngine::SpriteID, 6> vineAttackFrames{};
    std::array<ECSEngine::SpriteID, 5> vineDeathFrames{};
    ECSEngine::SpriteID terrainTop{0}, terrainBlock{0};
    ECSEngine::SpriteID powerCoreSprite{0}, walkieTalkieSprite{0}, firstAidSprite{0}, compassSprite{0};
    ECSEngine::SpriteID sporeSprite{0}, platformSprite{0}, gateSprite{0};
    ECSEngine::ShaderID projectileShader{ECSEngine::kNoShader}, portalShader{ECSEngine::kNoShader};
};


struct GameBalance {
    int normalEnemyHits{kNormalEnemyHitsToDefeat}; int bossHits{kBossHitsToDefeat};
    int attackCooldownFrames{kAttackCooldownFrames}; int projectileLifetimeFrames{kProjectileLifetimeFrames};
    int normalEnemiesPerWave{3}; int normalWavesPerZone{3}; float normalEnemySpeed{1.8f};
    float bossSpeed{2.9f}; float normalEnemyPursuitRange{560}; float bossPursuitRange{900};
    int bossContactDamage{2};
    int vineHits{2};
};

}  // namespace Game
