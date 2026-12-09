#include "ShaderManager.h"

#include <iostream>

namespace ECSEngine {

bool ShaderManager::RegisterShader(const std::string& shaderPath, const std::string& shaderName) {
    if (mShaders.count(shaderName)) return true;
    if (!sf::Shader::isAvailable()) {
        std::cerr << "ShaderManager: shaders are not supported on this computer\n";
        return false;
    }
    // Load in place: sf::Shader owns an OpenGL program, so it is created inside the map
    // instead of being copied in.
    sf::Shader& shader = mShaders[shaderName];
    if (!shader.loadFromFile(shaderPath, sf::Shader::Type::Fragment)) {
        std::cerr << "ShaderManager: could not load " << shaderPath << "\n";
        mShaders.erase(shaderName);
        return false;
    }
    shader.setUniform("texture", sf::Shader::CurrentTexture);
    return true;
}

sf::Shader* ShaderManager::GetShader(const std::string& shaderName) {
    auto it = mShaders.find(shaderName);
    return it == mShaders.end() ? nullptr : &it->second;
}

}  // namespace ECSEngine
