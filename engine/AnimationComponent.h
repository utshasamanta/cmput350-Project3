#pragma once

#include <array>
#include <cstddef>

#include "SpriteManager.h"

namespace ECSEngine {

struct AnimationComponent {
    std::array<SpriteID, 8> frames{};
    std::size_t frameCount{1};
    std::size_t currentFrame{0};
    int ticksPerFrame{5};
    int frameTicks{0};
    bool loop{true};
    bool playing{true};
    bool finished{false};
};

}  // namespace ECSEngine
