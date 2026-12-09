#pragma once

#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace ECSEngine {

enum tSystemReturn { kContinue, kExit };

template <typename... Components>
class EngineView;
template <typename... Components>
class SceneView;

// A system is code that runs once per frame over the entities of ONE scene.
// Run() gets two views:
//   engine - resources shared by every scene (sprites, sounds, shaders, the scene stack)
//   scene  - resources owned by the scene being run (entities, systems, window/camera)
// Neither pointer may be stored: both are only guaranteed valid during the call.
// Returning kExit tells the engine this scene is finished (it is popped off the stack).
template <typename... Components>
class System {
public:
    virtual ~System() = default;
    virtual tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) = 0;

    // Called instead of Run() when the scene is not on top of the stack but is still visible
    // under a see-through scene (e.g. the game under the pause menu). Only drawing systems
    // override it; game logic must not run here, so the scene stays frozen.
    virtual void Draw(EngineView<Components...>*, SceneView<Components...>*) {}

    virtual const std::string& GetName() const = 0;
};

// Owns the systems of one scene and runs them in the order they were added.
// Systems are held by unique_ptr, so they are destroyed with the SystemManager (with its scene).
template <typename... Components>
class SystemManager {
public:
    // Runs every system once. Stops early and returns kExit if any system returns kExit.
    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) {
        for (auto& system : mSystems) {
            if (system->Run(engine, scene) == kExit) {
                std::cout << system->GetName() << " finished its scene\n";
                return kExit;
            }
        }
        return kContinue;
    }

    // Calls Draw() on every system, in order (used for scenes shown under the top scene).
    void Draw(EngineView<Components...>* engine, SceneView<Components...>* scene) {
        for (auto& system : mSystems) system->Draw(engine, scene);
    }

    // Takes ownership of the system. Systems run in the order they are added.
    void AddSystem(std::unique_ptr<System<Components...>>&& system) {
        mSystems.push_back(std::move(system));
    }
    void ClearSystems() { mSystems.clear(); }

private:
    std::vector<std::unique_ptr<System<Components...>>> mSystems;
};

}  // namespace ECSEngine
