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
    // The first two cells extend the vine, and the last cell retracts it.
    // Only the three frames around full extension can grab Eleven.
    switch (frame) {
        case 2: return VineFrameBox(root, sprite, {{38.0f, 63.0f}, 71.0f, 56.0f});
        case 3: return VineFrameBox(root, sprite, {{34.0f, 26.0f}, 77.0f, 63.0f});
        case 4: return VineFrameBox(root, sprite, {{32.0f, 49.0f}, 68.0f, 61.0f});
        default: return std::nullopt;
    }
}

}  // namespace Game
