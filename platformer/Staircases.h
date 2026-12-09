#pragma once

#include <algorithm>
#include <array>

#include "AnimationComponent.h"
#include "CollisionComponent.h"
#include "EntityManager.h"
#include "GameData.h"
#include "LocationComponent.h"
#include "SpriteComponent.h"

namespace Game {

// AI-assisted: the heights are in 64-unit tiles above the main floor in world.map.
struct Staircase {
    float startX;
    std::array<int, 4> left;
    float gap;
    std::array<int, 4> right;
    float vineHeight;
    int warningFrames;
    int attackFrameTicks;
    int recoveryFrames;
};

inline constexpr float kStairTileSize = 64.0f;
inline constexpr float kStairFloor = 640.0f;
inline constexpr float kVineWidth = 128.0f;

// A held jump rises 190 units and covers roughly 250 units on level landings.
// Individual rises are at most 128 units and the largest gap is 192 units.
inline constexpr std::array<Staircase, 4> kStaircases{{
    {800.0f,  {1, 2, 2, 0}, 128.0f, {2, 1, 0, 0}, 256.0f, 36, 6, 96},
    {1728.0f, {1, 2, 3, 3}, 192.0f, {3, 2, 1, 0}, 320.0f, 32, 5, 90},
    {2944.0f, {1, 2, 3, 0}, 160.0f, {3, 2, 1, 0}, 352.0f, 29, 4, 90},
    {4096.0f, {1, 3, 4, 4}, 192.0f, {4, 3, 1, 0}, 400.0f, 26, 4, 84},
}};

template <typename... Components>
void CreateStairSide(ECSEngine::EntityManager<Components...>& entities, const GameAssets& assets,
                     float x, const std::array<int, 4>& heights) {
    for (const int height : heights) {
        if (height == 0) {
            break;
        }
        const float top = kStairFloor - height * kStairTileSize;
        for (int row = 0; row < height; ++row) {
            const float y = top + row * kStairTileSize;
            const auto tile = entities.CreateEntity("stair-terrain");
            entities.AddComponent(tile, ECSEngine::LocationComponent{{x, y}});
            entities.AddComponent(tile, ECSEngine::SpriteComponent{
                row == 0 ? assets.terrainTop : assets.terrainBlock,
                {{0.0f, 0.0f}, kStairTileSize, kStairTileSize}, true});
            if (row == 0) {
                ECSEngine::CollisionComponent solid{};
                solid.staticEntity = true;
                solid.collisionBox = {{0.0f, 0.0f}, kStairTileSize, height * kStairTileSize};
                entities.AddComponent(tile, solid);
            }
        }
        x += kStairTileSize;
    }
}

template <typename... Components>
ECSEngine::EntityID CreateStaircase(ECSEngine::EntityManager<Components...>& entities,
                                    const GameAssets& assets, const GameBalance& balance,
                                    const Staircase& stairs) {
    const auto leftColumns = std::count_if(stairs.left.begin(), stairs.left.end(),
                                           [](int height) { return height > 0; });
    const float gapLeft = stairs.startX + leftColumns * kStairTileSize;
    const float gapRight = gapLeft + stairs.gap;
    CreateStairSide(entities, assets, stairs.startX, stairs.left);
    CreateStairSide(entities, assets, gapRight, stairs.right);

    // A low one-way ledge lets players climb out of the deepest gaps.
    if (stairs.right.front() >= 3) {
        const auto ledge = entities.CreateEntity("stair-rescue-ledge");
        entities.AddComponent(ledge, ECSEngine::LocationComponent{
            {gapRight - kStairTileSize, kStairFloor - 2.0f * kStairTileSize}});
        ECSEngine::SpriteComponent sprite{
            assets.terrainTop, {{0.0f, 0.0f}, kStairTileSize, 12.0f}, true};
        sprite.layer = 2;
        entities.AddComponent(ledge, sprite);
        ECSEngine::CollisionComponent solid{};
        solid.staticEntity = true;
        solid.oneWay = true;
        solid.collisionBox = {{0.0f, 0.0f}, kStairTileSize, 12.0f};
        entities.AddComponent(ledge, solid);
    }

    const auto vine = entities.CreateEntity("attacking-vine");
    entities.AddComponent(vine, ECSEngine::LocationComponent{{gapLeft + stairs.gap / 2.0f, kStairFloor}});
    ECSEngine::SpriteComponent sprite{
        assets.vineIdleFrames[0], {{-kVineWidth / 2.0f, -stairs.vineHeight}, kVineWidth, stairs.vineHeight}, true};
    sprite.layer = 6;
    entities.AddComponent(vine, sprite);
    ECSEngine::AnimationComponent animation;
    std::copy(assets.vineIdleFrames.begin(), assets.vineIdleFrames.end(), animation.frames.begin());
    animation.frameCount = assets.vineIdleFrames.size();
    animation.ticksPerFrame = 9;
    entities.AddComponent(vine, animation);
    entities.AddComponent(vine, VineComponent{balance.vineHits, stairs.warningFrames,
        stairs.attackFrameTicks, stairs.recoveryFrames, stairs.gap / 2.0f + 48.0f});
    return vine;
}

}  // namespace Game
