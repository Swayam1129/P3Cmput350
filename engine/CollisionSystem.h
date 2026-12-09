#pragma once

#include <string>

#include "CameraComponent.h"
#include "CollisionComponent.h"
#include "EntityManager.h"
#include "InputComponent.h"
#include "LocationComponent.h"
#include "MathUtil.h"
#include "ScoreComponent.h"
#include "SoundNames.h"
#include "SystemManager.h"
#include <algorithm>
#include <vector>

namespace ECSEngine {

const float kShakeMinSpeed = 6.0f;    // slower impacts do not shake the camera
const float kShakeStrength = 0.6f;    // shake offset (pixels) per unit of impact speed
const int kShakeFrames = 10;
// The map's spike hitbox (y 10..54) is shorter than the drawn spikes (y 0..64), so being
// stopped by a neighbouring tile could leave you visually touching spikes without dying.
// Any entity within this many pixels above/below a damaging box counts as touching it.
const float kSpikeTouchReach = 11.0f;
const float kBounce = 0.7f;         // speed kept by a star after each bounce
const float kStarRestSpeed = 1.5f;  // slower vertical bounces than this just stop on the ground
const float kStarRollFriction = 0.9f;

// Resolves collisions between moving entities and static entities (tiles).
// Static entities are assumed to stay where the map put them (their boxes are cached).
// For each moving entity it replays this frame's movement in two steps, starting from
// previousCollisionBox (saved by CollisionLateSystem):
//   1. move sideways  -> if it hits a tile, stop at the tile edge (onLeftWall / onRightWall)
//   2. move up/down   -> if it hits a tile, stop at the tile edge (onGround / onCeiling)
// Doing the two axes separately stops entities from catching on tile corners.
// Touching a damaging tile (spikes) sends an entity with a RespawnComponent back to its
// respawn point. A landing sound plays on the frame the player lands.
// When the player hits a tile fast enough, the camera shakes in the direction of the hit,
// more strongly the faster the player was moving.
//
// Moving entities without an InputComponent (enemies) bounce off walls instead of stopping,
// so a walking enemy turns around when it hits a wall.
// Collisions between two moving entities (player vs enemy, player vs gem) are game rules,
// so they are handled by the game's own systems, not here.
template <typename... Components>
class CollisionSystem : public System<Components...> {
public:
    const std::string& GetName() const override {
        static std::string name("CollisionSystem");
        return name;
    }

    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) override {
        auto& em = scene->GetEntityManager();

        // Find the camera shake (if any) so hits can trigger it. Only the CameraShake storage
        // is searched, not every entity.
        mShake = nullptr;
        auto& shakes = em.template GetComponentStorage<CameraShake>();
        for (size_t i = 0; i < shakes.mStorage.size() && !mShake; ++i)
            if (shakes.mValid[i]) mShake = &shakes.mStorage[i];

        // Static tiles never move, so their world boxes are collected once (on the first
        // frame) and reused every frame after that.
        if (!mStaticReady) {
            for (const Entity& e : em) {
                EntityID id = e.GetID();
                if (!IsCollider(em, id)) continue;
                const auto& col = em.template GetComponent<CollisionComponent>(id);
                if (!col.staticEntity) continue;
                const Point2D& loc = em.template GetComponent<LocationComponent>(id).loc;
                mStatic.push_back({Offset(col.collisionBox, loc), col.doesDamage != 0});
            }
            mStaticReady = true;
        }

        for (const Entity& e : em) {
            EntityID id = e.GetID();
            if (!IsCollider(em, id) || !em.template HasComponent<MovementComponent>(id)) continue;
            auto& col = em.template GetComponent<CollisionComponent>(id);
            if (col.staticEntity) continue;
            ResolveStatic(engine, scene, id, col);
        }

        return kContinue;
    }

private:
    struct StaticBox {
        Rect box;
        bool damage;
    };

    template <typename EM>
    static bool IsCollider(EM& em, EntityID id) {
        return em.IsValid(id) && em.template HasComponent<CollisionComponent>(id) &&
               em.template HasComponent<LocationComponent>(id);
    }

    void ResolveStatic(EngineView<Components...>* engine, SceneView<Components...>* scene, EntityID id, CollisionComponent& col) {
        auto& em = scene->GetEntityManager();
        Point2D& loc = em.template GetComponent<LocationComponent>(id).loc;
        Point2D& v = em.template GetComponent<MovementComponent>(id).velocity;

        bool isPlayer = em.template HasComponent<InputComponent>(id);
        bool bouncy = !isPlayer;
        bool wasOnGround = col.onGround;
        col.onGround = col.onCeiling = col.onLeftWall = col.onRightWall = 0;
        bool hurt = false;
        float hitX = 0, hitY = 0;  // signed speed at impact, for screen shake

        Rect now = Offset(col.collisionBox, loc);
        Rect box = col.previousCollisionBox;
        float dx = now.topLeft.x - box.topLeft.x;
        float dy = now.topLeft.y - box.topLeft.y;

        // 1. sideways
        box.topLeft.x += dx;
        for (const StaticBox& s : mStatic) {
            if (!Overlaps(box, s.box)) continue;
            hurt = hurt || s.damage;
            if (dx > 0) {
                box.topLeft.x = s.box.topLeft.x - box.width;
                col.onRightWall = 1;
            } else if (dx < 0) {
                box.topLeft.x = s.box.topLeft.x + s.box.width;
                col.onLeftWall = 1;
            }
            if (dx != 0) {
                hitX = dx;
                v.x = bouncy ? -v.x * kBounce : 0.0f;
            }
        }

        // 2. up / down
        box.topLeft.y += dy;
        for (const StaticBox& s : mStatic) {
            if (!Overlaps(box, s.box)) continue;
            hurt = hurt || s.damage;
            if (dy > 0) {
                box.topLeft.y = s.box.topLeft.y - box.height;
                col.onGround = 1;
            } else if (dy < 0) {
                box.topLeft.y = s.box.topLeft.y + s.box.height;
                col.onCeiling = 1;
            }
            if (dy != 0) {
                hitY = dy;
                v.y = bouncy ? -v.y * kBounce : 0.0f;
                if (bouncy && dy > 0) {
                    if (v.y > -kStarRestSpeed) v.y = 0;  // too slow to bounce again: rest
                    v.x *= kStarRollFriction;
                }
            }
        }

        // touching spikes (see kSpikeTouchReach) also hurts
        Rect touch{Point2D(box.topLeft.x - 1.0f, box.topLeft.y - kSpikeTouchReach),
                   box.width + 2.0f, box.height + 2.0f * kSpikeTouchReach};
        for (const StaticBox& s : mStatic)
            if (s.damage && Overlaps(touch, s.box)) hurt = true;

        loc.x = box.topLeft.x - col.collisionBox.topLeft.x;
        loc.y = box.topLeft.y - col.collisionBox.topLeft.y;

        if (hurt && em.template HasComponent<RespawnComponent>(id)) {
            auto& respawn = em.template GetComponent<RespawnComponent>(id);
            loc = respawn.loc;
            ++respawn.deaths;
            v = Point2D(0.0f, 0.0f);
            col.onGround = col.onCeiling = col.onLeftWall = col.onRightWall = 0;
            if (isPlayer) engine->GetSoundManager().GetSound(kHurtSound).play();
            return;
        }
        if (isPlayer && col.onGround && !wasOnGround)
            engine->GetSoundManager().GetSound(kLandSound).play();
        if (isPlayer && mShake) {
            float sx = (hitX > kShakeMinSpeed || hitX < -kShakeMinSpeed) ? hitX : 0.0f;
            float sy = (hitY > kShakeMinSpeed || hitY < -kShakeMinSpeed) ? hitY : 0.0f;
            if (sx != 0 || sy != 0) {
                mShake->offset = Point2D(sx * kShakeStrength, sy * kShakeStrength);
                mShake->frameLimit = kShakeFrames;
            }
        }
    }

    std::vector<StaticBox> mStatic;  // world boxes of all static tiles (built on the first frame)
    bool mStaticReady = false;       // static tiles must not move or be removed after loading
    CameraShake* mShake = nullptr;   // camera shake found this frame (valid only during Run)
};

}  // namespace ECSEngine
