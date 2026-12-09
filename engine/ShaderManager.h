#pragma once

#include <cstddef>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include <SFML/Graphics/Rect.hpp>
#include <SFML/Graphics/Shader.hpp>

namespace ECSEngine {

using ShaderID = std::size_t;
inline constexpr ShaderID kNoShader = std::numeric_limits<ShaderID>::max();

enum class ShaderTextureMode { None, Atlas, SpriteRegion };

class ShaderManager {
public:
    [[nodiscard]] ShaderID RegisterFragmentShader(const std::string& path,
                                                   bool usesCurrentTexture = true);
    [[nodiscard]] ShaderID RegisterFragmentShader(const std::string& path,
                                                   ShaderTextureMode textureMode);
    [[nodiscard]] sf::Shader& GetShader(ShaderID id);
    [[nodiscard]] bool UsesSpriteRegion(ShaderID id) const;
    void SetSpriteRegion(ShaderID id, const sf::IntRect& region, sf::Vector2u atlasSize);
    void SetFloat(ShaderID id, const std::string& name, float value);

private:
    struct ShaderResource {
        std::unique_ptr<sf::Shader> shader;
        ShaderTextureMode textureMode;
    };
    std::vector<ShaderResource> mShaders;
};

}  // namespace ECSEngine
