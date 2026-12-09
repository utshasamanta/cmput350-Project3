#pragma once

#include <bitset>
#include <limits>
#include <unordered_map>

#include "MathUtil.h"
#include "ShaderManager.h"
#include "SpriteManager.h"
#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/Sprite.hpp>
#include <SFML/Graphics/Texture.hpp>

namespace ECSEngine {

// The sprite rectangle is relative to the entity location in the world
// This is only defined if an entity also has a LocationComponent.
class SpriteComponent {
public:
    SpriteID textureID;
    Rect bounds;
    bool worldSpace;  // If false, this sprite is drawn in screen space instead of world space
    int layer{0};
    float parallaxFactor{1.0f};
    bool flipHorizontal{false};
    sf::Color tint{sf::Color::White};
    ShaderID shaderID{kNoShader};
private:
};

}  // namespace ECSEngine
