#pragma once

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "EntityManager.h"
#include "LocationComponent.h"
#include "MathUtil.h"
#include "SpriteComponent.h"
#include "SpriteManager.h"
#include "SystemManager.h"
#include <SFML/Graphics/RenderStates.hpp>
#include <SFML/Graphics/Vertex.hpp>

namespace ECSEngine {

// Draws every entity that has a SpriteComponent and a LocationComponent.
//
// Batching: all sprites live in the SpriteManager's single sprite sheet, so instead of one draw
// call per sprite, the system builds one vertex list (2 triangles = 6 vertices per sprite) for
// each (layer, shader) pair and draws each list with ONE draw call.
//
// Parallax: world-space sprites on layer L use parallax factor P = mParallax[L] (1 if not set).
// The camera center seen by that layer is P * camera center, so P = 0 never moves,
// P = 0.5 moves at half speed, P = 1 moves with the world. Screen-space sprites ignore it.
//
// Animation: Run() advances every animated SpriteComponent by one frame before drawing.
// Draw() (used while the scene is paused under another scene) draws without animating.
//
// Shaders get two uniforms every frame: "texture" (the sheet) and "time" (seconds).
// The engine calls display() after all systems have run, so this system never does.
template <typename... Components>
class SpriteSystem : public System<Components...> {
public:
    // parallax[i] is the factor for layer i. Layers without a value use 1.
    explicit SpriteSystem(std::vector<float> parallax = {}) : mParallax(std::move(parallax)) {}

    const std::string& GetName() const override {
        static std::string name = "SpriteSystem";
        return name;
    }

    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) override {
        Animate(scene);
        Draw(engine, scene);
        return kContinue;
    }

    void Draw(EngineView<Components...>* engine, SceneView<Components...>* scene) override {
        auto& em = scene->GetEntityManager();
        auto& sprites = engine->GetSpriteManager();
        auto& wm = scene->GetWindowManager();
        auto window = wm.GetWindow();
        Rect screen = wm.GetWindowBounds();
        Point2D camera = wm.GetWorldCenter();
        float scale = wm.GetWorldScale();

        for (auto& batch : mBatches) batch.second.clear();  // keep the memory, drop old vertices

        for (const Entity& e : em) {
            EntityID id = e.GetID();
            if (!em.IsValid(id) || !em.template HasComponent<SpriteComponent>(id) ||
                !em.template HasComponent<LocationComponent>(id))
                continue;
            const SpriteComponent& sc = em.template GetComponent<SpriteComponent>(id);
            const Point2D& loc = em.template GetComponent<LocationComponent>(id).loc;

            Rect r{{loc.x + sc.bounds.topLeft.x, loc.y + sc.bounds.topLeft.y},
                   sc.bounds.width, sc.bounds.height};
            if (sc.worldSpace) {
                float p = Parallax(sc.layer);
                // window = (world - P*camera) / scale + windowCenter
                r.topLeft.x = (r.topLeft.x - p * camera.x) / scale + screen.width / 2.0f;
                r.topLeft.y = (r.topLeft.y - p * camera.y) / scale + screen.height / 2.0f;
                r.width /= scale;
                r.height /= scale;
            }
            // Skip sprites that are completely off screen.
            if (r.topLeft.x > screen.width || r.topLeft.y > screen.height ||
                r.topLeft.x + r.width < 0 || r.topLeft.y + r.height < 0)
                continue;

            AddQuad(mBatches[{sc.layer, sc.shader}], r, sprites.GetSheetRect(sc.textureID),
                    sc.color, sc.flipX);
        }

        sf::RenderStates states;
        states.texture = &sprites.GetTexture();
        float time = engine->GetTime();
        for (auto& [key, vertices] : mBatches) {
            if (vertices.empty()) continue;
            states.shader = key.second;
            if (key.second) key.second->setUniform("time", time);
            window->draw(vertices.data(), vertices.size(), sf::PrimitiveType::Triangles, states);
        }
    }

private:
    float Parallax(int layer) const {
        if (layer >= 0 && layer < static_cast<int>(mParallax.size())) return mParallax[layer];
        return 1.0f;
    }

    static void Animate(SceneView<Components...>* scene) {
        auto& storage = scene->GetEntityManager().template GetComponentStorage<SpriteComponent>();
        for (size_t i = 0; i < storage.mStorage.size(); ++i) {
            if (!storage.mValid[i]) continue;
            SpriteComponent& sc = storage.mStorage[i];
            if (sc.frameCount <= 1) continue;
            if (++sc.frameTimer < sc.frameDelay) continue;
            sc.frameTimer = 0;
            if (sc.currentFrame + 1 < sc.frameCount)
                ++sc.currentFrame;
            else if (sc.loop)
                sc.currentFrame = 0;
            sc.textureID = sc.frames[sc.currentFrame];
        }
    }

    // Two triangles covering r (window pixels), showing tex (sheet pixels).
    static void AddQuad(std::vector<sf::Vertex>& v, const Rect& r, const sf::FloatRect& tex,
                        const sf::Color& color, bool flipX) {
        float left = r.topLeft.x, top = r.topLeft.y;
        float right = left + r.width, bottom = top + r.height;
        float u0 = tex.position.x, u1 = tex.position.x + tex.size.x;
        float v0 = tex.position.y, v1 = tex.position.y + tex.size.y;
        if (flipX) std::swap(u0, u1);
        sf::Vertex tl{{left, top}, color, {u0, v0}};
        sf::Vertex tr{{right, top}, color, {u1, v0}};
        sf::Vertex br{{right, bottom}, color, {u1, v1}};
        sf::Vertex bl{{left, bottom}, color, {u0, v1}};
        v.push_back(tl);
        v.push_back(tr);
        v.push_back(br);
        v.push_back(tl);
        v.push_back(br);
        v.push_back(bl);
    }

    std::vector<float> mParallax;
    // One vertex list per (layer, shader). std::map keeps the layers in drawing order.
    std::map<std::pair<int, sf::Shader*>, std::vector<sf::Vertex>> mBatches;
};

}  // namespace ECSEngine
