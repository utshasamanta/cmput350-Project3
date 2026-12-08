#include "ShaderManager.h"

#include <filesystem>
#include <stdexcept>

namespace ECSEngine {

// AI-assisted: bind the atlas sampler and record which shaders require per-region uniforms.
ShaderID ShaderManager::RegisterFragmentShader(const std::string& path,
                                               bool usesCurrentTexture) {
    return RegisterFragmentShader(path, usesCurrentTexture ? ShaderTextureMode::Atlas
                                                          : ShaderTextureMode::None);
}

ShaderID ShaderManager::RegisterFragmentShader(const std::string& path,
                                               ShaderTextureMode textureMode) {
    auto shader =
        std::make_unique<sf::Shader>(std::filesystem::path(path), sf::Shader::Type::Fragment);
    if (!shader->isAvailable()) {
        throw std::runtime_error("Shader support is unavailable for: " + path);
    }
    if (textureMode != ShaderTextureMode::None) {
        shader->setUniform("texture", sf::Shader::CurrentTexture);
    }
    mShaders.push_back({std::move(shader), textureMode});
    return mShaders.size() - 1;
}

sf::Shader& ShaderManager::GetShader(ShaderID id) {
    if (id >= mShaders.size()) {
        throw std::out_of_range("Invalid ShaderID");
    }
    return *mShaders[id].shader;
}

bool ShaderManager::UsesSpriteRegion(ShaderID id) const {
    return mShaders.at(id).textureMode == ShaderTextureMode::SpriteRegion;
}

void ShaderManager::SetSpriteRegion(ShaderID id, const sf::IntRect& region,
                                    sf::Vector2u atlasSize) {
    const sf::Vector2f size(atlasSize);
    GetShader(id).setUniform("atlasRegion", sf::Glsl::Vec4{
        region.position.x / size.x, region.position.y / size.y,
        region.size.x / size.x, region.size.y / size.y});
}

void ShaderManager::SetFloat(ShaderID id, const std::string& name, float value) {
    GetShader(id).setUniform(name, value);
}

}  // namespace ECSEngine
