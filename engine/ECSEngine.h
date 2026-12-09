#pragma once

#include <bitset>
#include <memory>
#include <optional>
#include <type_traits>
#include <vector>

#include "CollisionComponent.h"
#include "EntityManager.h"
#include "InputComponent.h"
#include "LocationComponent.h"
#include "MathUtil.h"
#include "Scene.h"
#include "ShaderManager.h"
#include "SoundManager.h"
#include "SpriteManager.h"
#include "SystemManager.h"
#include "WindowManager.h"
#include <SFML/Graphics.hpp>
#include <SFML/Window.hpp>

namespace ECSEngine {

// What a system sees of the engine: the resources shared by ALL scenes, plus the scene stack.
// Every reference returned here is valid for the whole life of the engine.
template <typename... Components>
class EngineView {
public:
    virtual ~EngineView() = default;
    virtual SoundManager& GetSoundManager() = 0;
    virtual SpriteManager& GetSpriteManager() = 0;
    virtual ShaderManager& GetShaderManager() = 0;

    // Creates a new, empty scene that draws into the engine's window. It is not on the
    // stack until it is passed to AddScene(). The caller fills it with entities and systems.
    virtual std::shared_ptr<SceneView<Components...>> MakeScene(const std::string& name) = 0;
    // Pushes a scene on top of the stack. Takes effect at the END of the current frame, so a
    // system can call it in the middle of running without breaking the scene it is in.
    virtual void AddScene(std::shared_ptr<SceneView<Components...>> scene) = 0;
    // Removes the top scene at the end of the current frame. Can be called more than once in a
    // frame to pop several scenes. Pops happen before pushes from the same frame.
    virtual void PopScene() = 0;
    // The scene currently on top (the one running). nullptr if the stack is empty.
    virtual std::shared_ptr<SceneView<Components...>> GetScene() = 0;
    // Ends the game at the end of the current frame (every scene is removed).
    virtual void Quit() = 0;

    // Seconds since the engine started running (used e.g. to animate shaders).
    virtual float GetTime() const = 0;
};

// The engine: owns the window, the shared managers and the stack of scenes.
// Each frame it reads input, clears the window, runs the TOP scene (drawing the scene under
// it first if the top scene is see-through), and then calls display().
// Run() returns when the window is closed or the stack becomes empty.
template <typename... Components>
class ECSEngine : public EngineView<Components...> {
public:
    using Scene = SceneView<Components...>;

    ECSEngine(unsigned int width, unsigned int height, const std::string& name);
    ~ECSEngine();

    void Run();

    SoundManager& GetSoundManager() override { return mSoundManager; }
    SpriteManager& GetSpriteManager() override { return mSpriteManager; }
    ShaderManager& GetShaderManager() override { return mShaderManager; }

    std::shared_ptr<Scene> MakeScene(const std::string& name) override {
        // ECSScene's constructor is private (only the engine may create scenes), so
        // make_shared cannot be used here.
        return std::shared_ptr<Scene>(new ECSScene<Components...>(mWindowManager.GetWindow(), name));
    }
    void AddScene(std::shared_ptr<Scene> scene) override { mNewScenes.push_back(scene); }
    void PopScene() override { ++mPops; }
    std::shared_ptr<Scene> GetScene() override {
        return mScenes.empty() ? nullptr : mScenes.back();
    }
    void Quit() override { mQuit = true; }
    float GetTime() const override { return mClock.getElapsedTime().asSeconds(); }

    // The window shared by all scenes (also reachable through any scene's WindowManager).
    WindowManager& GetWindowManager() { return mWindowManager; }

private:
    bool ProcessEvents();
    void ApplySceneChanges();
    void DebugDraw(Scene& scene);
    void UpdateInput(Scene& scene, bool newFrame, int key, bool pressed);

    WindowManager mWindowManager;  // owns the window; scenes get their own camera on it
    SpriteManager mSpriteManager;
    SoundManager mSoundManager;
    ShaderManager mShaderManager;

    std::vector<std::shared_ptr<Scene>> mScenes;     // the stack; back() is on top
    std::vector<std::shared_ptr<Scene>> mNewScenes;  // pushed during this frame
    int mPops = 0;                                   // pops requested during this frame
    bool mQuit = false;
    sf::Clock mClock;

    bool mDebug = false;  // F1 toggles collision boxes of the top scene

    // A key pressed and released between two frames would never be seen as down, so its
    // release is delayed by one frame.
    std::bitset<sf::Keyboard::ScancodeCount> mPressedThisFrame;
    std::vector<int> mDelayedReleases;
};

template <typename... Components>
ECSEngine<Components...>::ECSEngine(unsigned int width, unsigned int height,
                                    const std::string& name)
    : mWindowManager(width, height, name) {}

template <typename... Components>
ECSEngine<Components...>::~ECSEngine() {
    // Scenes go first: their entities may refer to sprites, sounds and shaders.
    mNewScenes.clear();
    mScenes.clear();
    auto window = mWindowManager.GetWindow();
    if (window->isOpen()) window->close();
}

// Applies the pops and pushes requested during the frame that just finished.
template <typename... Components>
void ECSEngine<Components...>::ApplySceneChanges() {
    if (mQuit) {
        mScenes.clear();
        mNewScenes.clear();
        mPops = 0;
        return;
    }
    for (; mPops > 0 && !mScenes.empty(); --mPops) mScenes.pop_back();
    mPops = 0;
    for (auto& scene : mNewScenes) mScenes.push_back(scene);
    mNewScenes.clear();
}

template <typename... Components>
void ECSEngine<Components...>::Run() {
    auto window = mWindowManager.GetWindow();
    ApplySceneChanges();  // scenes added before Run()
    while (window->isOpen() && !mScenes.empty()) {
        if (!ProcessEvents()) break;

        std::shared_ptr<Scene> top = mScenes.back();  // keeps the scene alive this frame
        if (top->IsSeeThrough() && mScenes.size() >= 2) {
            Scene& below = *mScenes[mScenes.size() - 2];
            window->clear(below.GetClearColor());
            below.DrawOnly(this);
        } else {
            window->clear(top->GetClearColor());
        }

        if (top->DoOneFrame(this) == kSceneDone) PopScene();
        if (mDebug) DebugDraw(*top);
        window->display();

        ApplySceneChanges();
    }
    if (window->isOpen()) window->close();
}

// Writes a key change (or, when newFrame is true, last frame's keys) into every InputComponent
// of the scene.
template <typename... Components>
void ECSEngine<Components...>::UpdateInput(Scene& scene, bool newFrame, int key, bool pressed) {
    constexpr bool kHasInput = (std::is_same_v<InputComponent, Components> || ...);
    if constexpr (kHasInput) {
        auto& inputs = scene.GetEntityManager().template GetComponentStorage<InputComponent>();
        for (size_t i = 0; i < inputs.mStorage.size(); ++i) {
            if (!inputs.mValid[i]) continue;
            if (newFrame)
                inputs.mStorage[i].lastKeydown = inputs.mStorage[i].keydown;
            else
                inputs.mStorage[i].keydown[key] = pressed;
        }
    }
}

// Reads all pending SFML events. Returns false when the window was closed.
// Key changes go to the InputComponents of EVERY scene on the stack (not just the top one),
// so a paused scene still knows which keys are held when it becomes the top scene again and
// does not see an old key press as a new one.
template <typename... Components>
bool ECSEngine<Components...>::ProcessEvents() {
    for (auto& scene : mScenes) UpdateInput(*scene, true, 0, false);
    for (int key : mDelayedReleases)
        for (auto& scene : mScenes) UpdateInput(*scene, false, key, false);
    mDelayedReleases.clear();
    mPressedThisFrame.reset();

    auto window = mWindowManager.GetWindow();
    while (const std::optional event = window->pollEvent()) {
        if (event->template is<sf::Event::Closed>()) return false;

        bool pressed = false;
        sf::Keyboard::Scancode code = sf::Keyboard::Scancode::Unknown;
        if (const auto* key = event->template getIf<sf::Event::KeyPressed>()) {
            pressed = true;
            code = key->scancode;
        } else if (const auto* key = event->template getIf<sf::Event::KeyReleased>()) {
            code = key->scancode;
        } else {
            continue;
        }
        if (pressed && code == sf::Keyboard::Scancode::F1) mDebug = !mDebug;

        int index = static_cast<int>(code);
        if (index < 0 || index >= static_cast<int>(sf::Keyboard::ScancodeCount)) continue;
        if (pressed) {
            mPressedThisFrame[index] = true;
        } else if (mPressedThisFrame[index]) {
            mDelayedReleases.push_back(index);  // let this frame see the key as down
            continue;
        }
        for (auto& scene : mScenes) UpdateInput(*scene, false, index, pressed);
    }
    return true;
}

// Draws the collision box of every entity in the scene (green = static, red = moving).
template <typename... Components>
void ECSEngine<Components...>::DebugDraw(Scene& scene) {
    constexpr bool kHasCollision = (std::is_same_v<CollisionComponent, Components> || ...);
    constexpr bool kHasLocation = (std::is_same_v<LocationComponent, Components> || ...);
    if constexpr (kHasCollision && kHasLocation) {
        auto& em = scene.GetEntityManager();
        auto& wm = scene.GetWindowManager();
        for (const Entity& e : em) {
            EntityID id = e.GetID();
            if (!em.IsValid(id) || !em.template HasComponent<CollisionComponent>(id) ||
                !em.template HasComponent<LocationComponent>(id))
                continue;
            const auto& col = em.template GetComponent<CollisionComponent>(id);
            const auto& loc = em.template GetComponent<LocationComponent>(id).loc;
            Rect box = Offset(col.collisionBox, loc);
            if (col.staticEntity)
                wm.DebugFrameRect(box, 0, 200, 0);
            else
                wm.DebugFrameRect(box, 220, 0, 0);
        }
    }
}

}  // namespace ECSEngine
