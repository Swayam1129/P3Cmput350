#pragma once

#include <memory>
#include <string>

#include "EntityManager.h"
#include "SystemManager.h"
#include "WindowManager.h"

namespace ECSEngine {

enum tSceneReturn { kSceneContinue, kSceneDone };

template <typename... Components>
class EngineView;
template <typename... Components>
class ECSEngine;

// What a system sees of a scene. A scene is one independent part of the game (menu,
// gameplay, pause screen...). Every scene has its OWN entities, systems and camera, so
// scenes cannot see or break each other's entities.
//
// Stacking rules (how scenes behave when another scene is pushed on top of them):
//   - Only the top scene runs its systems (Run). Scenes underneath are paused.
//   - If the top scene is see-through (SetSeeThrough(true)), the scene directly under it is
//     drawn first (its systems' Draw()), frozen, and the top scene is drawn over it.
template <typename... Components>
class SceneView {
public:
    virtual ~SceneView() = default;
    virtual EntityManager<Components...>& GetEntityManager() = 0;
    virtual WindowManager& GetWindowManager() = 0;
    virtual SystemManager<Components...>& GetSystemManager() = 0;
    virtual tSceneReturn DoOneFrame(EngineView<Components...>* engine) = 0;
    virtual void DrawOnly(EngineView<Components...>* engine) = 0;

    virtual void SetSeeThrough(bool seeThrough) = 0;
    virtual bool IsSeeThrough() const = 0;
    virtual void SetClearColor(const sf::Color& color) = 0;
    virtual sf::Color GetClearColor() const = 0;
    virtual const std::string& GetName() const = 0;
};

// The concrete scene. Only the engine can create one (EngineView::MakeScene), so every scene
// shares the engine's window. All managers are members: they live exactly as long as the scene,
// and references returned by the getters are valid for the scene's whole lifetime.
template <typename... Components>
class ECSScene : public SceneView<Components...> {
public:
    EntityManager<Components...>& GetEntityManager() override { return mEntityManager; }
    WindowManager& GetWindowManager() override { return mWindowManager; }
    SystemManager<Components...>& GetSystemManager() override { return mSystemManager; }

    // Runs every system once. Returns kSceneDone when a system asked to end the scene.
    [[nodiscard]] tSceneReturn DoOneFrame(EngineView<Components...>* engine) override {
        if (mSystemManager.Run(engine, this) == kExit) return kSceneDone;
        return kSceneContinue;
    }

    // Draws the scene without updating it (used while it sits under a see-through scene).
    void DrawOnly(EngineView<Components...>* engine) override { mSystemManager.Draw(engine, this); }

    void SetSeeThrough(bool seeThrough) override { mSeeThrough = seeThrough; }
    bool IsSeeThrough() const override { return mSeeThrough; }
    void SetClearColor(const sf::Color& color) override { mClearColor = color; }
    sf::Color GetClearColor() const override { return mClearColor; }
    const std::string& GetName() const override { return mName; }

private:
    template <typename... T>
    friend class ECSEngine;

    ECSScene(std::shared_ptr<sf::RenderWindow> window, const std::string& name)
        : mWindowManager(window), mName(name) {}

    EntityManager<Components...> mEntityManager;
    SystemManager<Components...> mSystemManager;
    WindowManager mWindowManager;  // this scene's camera; the window itself is shared
    std::string mName;
    bool mSeeThrough = false;
    sf::Color mClearColor = sf::Color::Black;
};

}  // namespace ECSEngine
