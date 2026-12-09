#pragma once

#include <string>
#include <vector>

#include "EntityManager.h"
#include "ParticleComponent.h"
#include "SpriteComponent.h"
#include "SystemManager.h"

namespace ECSEngine {

// Ages every particle: fades (and optionally shrinks) its sprite near the end of its life and
// removes the entity when its life runs out. Movement and gravity are done by the normal
// MovementSystem / GravitySystem, so particles reuse the same physics as everything else.
// Entities are removed after the loop, because removing changes the storages being looped over.
template <typename... Components>
class ParticleSystem : public System<Components...> {
public:
    const std::string& GetName() const override {
        static std::string name = "ParticleSystem";
        return name;
    }

    tSystemReturn Run(EngineView<Components...>*, SceneView<Components...>* scene) override {
        auto& em = scene->GetEntityManager();
        mDead.clear();
        for (const Entity& e : em) {
            EntityID id = e.GetID();
            if (!em.IsValid(id) || !em.template HasComponent<ParticleComponent>(id)) continue;
            auto& p = em.template GetComponent<ParticleComponent>(id);
            if (--p.life <= 0) {
                mDead.push_back(id);
                continue;
            }
            if (p.life < p.fadeFrames && em.template HasComponent<SpriteComponent>(id)) {
                auto& sc = em.template GetComponent<SpriteComponent>(id);
                float t = static_cast<float>(p.life) / p.fadeFrames;  // 1 -> 0
                sc.color.a = static_cast<uint8_t>(255 * t);
                if (p.shrink) {
                    float size = sc.bounds.width;
                    float newSize = size * 0.93f;
                    sc.bounds.topLeft.x += (size - newSize) / 2.0f;
                    sc.bounds.topLeft.y += (size - newSize) / 2.0f;
                    sc.bounds.width = sc.bounds.height = newSize;
                }
            }
        }
        for (EntityID id : mDead) em.RemoveEntity(id);
        return kContinue;
    }

private:
    std::vector<EntityID> mDead;  // reused every frame to avoid allocations
};

}  // namespace ECSEngine
