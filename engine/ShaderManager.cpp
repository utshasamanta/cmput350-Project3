#include "ShaderManager.h"

#include <filesystem>
#include <stdexcept>

namespace ECSEngine {

ShaderID ShaderManager::RegisterFragmentShader(const std::string& path,
                                               bool usesCurrentTexture) {
    auto shader =
        std::make_unique<sf::Shader>(std::filesystem::path(path), sf::Shader::Type::Fragment);
    if (!shader->isAvailable()) {
        throw std::runtime_error("Shader support is unavailable for: " + path);
    }
    if (usesCurrentTexture) {
        shader->setUniform("texture", sf::Shader::CurrentTexture);
    }
    mShaders.push_back(std::move(shader));
    return mShaders.size() - 1;
}

sf::Shader& ShaderManager::GetShader(ShaderID id) {
    if (id >= mShaders.size()) {
        throw std::out_of_range("Invalid ShaderID");
    }
    return *mShaders[id];
}

void ShaderManager::SetFloat(ShaderID id, const std::string& name, float value) {
    GetShader(id).setUniform(name, value);
}

}  // namespace ECSEngine
