#pragma once

#include <string>
#include <unordered_map>

#include <SFML/Graphics/Shader.hpp>

namespace ECSEngine {

// Owns every shader used by the game, looked up by name.
// Shaders live in an unordered_map, so a shader never moves in memory once it is registered:
// the sf::Shader* returned by GetShader() stays valid for the whole life of the ShaderManager
// (the engine's lifetime). It is fine to store that pointer in a component (SpriteComponent).
// The manager owns the shader: never delete the pointer.
class ShaderManager {
public:
    ShaderManager() = default;
    ~ShaderManager() = default;
    ShaderManager(const ShaderManager&) = delete;
    ShaderManager& operator=(const ShaderManager&) = delete;

    // Loads a fragment shader from shaderPath and stores it as shaderName.
    // Returns false (and prints why) if shaders are not supported or the file does not compile.
    // Registering a name that already exists does nothing and returns true.
    bool RegisterShader(const std::string& shaderPath, const std::string& shaderName);

    // Returns the shader registered as shaderName, or nullptr if there is none (or it failed to
    // load). Drawing with a nullptr shader just draws normally, so a missing shader is harmless.
    sf::Shader* GetShader(const std::string& shaderName);

private:
    std::unordered_map<std::string, sf::Shader> mShaders;
};

}  // namespace ECSEngine
