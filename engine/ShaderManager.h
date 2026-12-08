#pragma once

#include <cstddef>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include <SFML/Graphics/Shader.hpp>

namespace ECSEngine {

using ShaderID = std::size_t;
inline constexpr ShaderID kNoShader = std::numeric_limits<ShaderID>::max();

class ShaderManager {
public:
    [[nodiscard]] ShaderID RegisterFragmentShader(const std::string& path,
                                                   bool usesCurrentTexture = true);
    [[nodiscard]] sf::Shader& GetShader(ShaderID id);
    void SetFloat(ShaderID id, const std::string& name, float value);

private:
    std::vector<std::unique_ptr<sf::Shader>> mShaders;
};

}  // namespace ECSEngine
