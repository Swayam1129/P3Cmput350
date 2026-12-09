#pragma once

#include <cstdint>

namespace ECSEngine {

// A short-lived visual effect (dust, sparkles, debris). A particle is a normal entity with
// Location + Movement + Sprite (+ Gravity if it should fall) + this component.
// ParticleSystem counts life down, fades the sprite out over the last fadeFrames frames,
// shrinks it if shrink is set, and removes the entity when life reaches 0.
struct ParticleComponent {
    int life = 30;        // frames left
    int fadeFrames = 15;  // fade out during the last fadeFrames frames
    bool shrink = false;  // also shrink toward the center while fading
};

}  // namespace ECSEngine
