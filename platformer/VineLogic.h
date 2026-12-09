#pragma once

#include <optional>

#include "CharacterComponents.h"
#include "MathUtil.h"
#include "SpriteComponent.h"

namespace Game {

// AI-assisted: move authored 128x256 frame coordinates into the vine's world rectangle.
inline ECSEngine::Rect VineFrameBox(ECSEngine::Point2D root, const ECSEngine::SpriteComponent& sprite,
                                    const ECSEngine::Rect& frameBox) {
    const float scaleX = sprite.bounds.width / 128.0f;
    const float scaleY = sprite.bounds.height / 256.0f;
    return {{root.x + sprite.bounds.topLeft.x + frameBox.topLeft.x * scaleX,
             root.y + sprite.bounds.topLeft.y + frameBox.topLeft.y * scaleY},
            frameBox.width * scaleX, frameBox.height * scaleY};
}

inline std::optional<ECSEngine::Rect> VineAttackBox(const VineComponent& vine, std::size_t frame,
                                                   ECSEngine::Point2D root,
                                                   const ECSEngine::SpriteComponent& sprite) {
    if (vine.state != VineState::Attacking) {
        return std::nullopt;
    }
    // AI-assisted hitboxes follow the visible extension and retraction of the vine.
    switch (frame) {
        case 1: return VineFrameBox(root, sprite, {{36.0f, 82.0f}, 76.0f, 72.0f});
        case 2: return VineFrameBox(root, sprite, {{32.0f, 45.0f}, 82.0f, 90.0f});
        case 3: return VineFrameBox(root, sprite, {{28.0f, 8.0f}, 88.0f, 108.0f});
        case 4: return VineFrameBox(root, sprite, {{28.0f, 30.0f}, 84.0f, 100.0f});
        case 5: return VineFrameBox(root, sprite, {{34.0f, 68.0f}, 76.0f, 82.0f});
        default: return std::nullopt;
    }
}

}  // namespace Game
