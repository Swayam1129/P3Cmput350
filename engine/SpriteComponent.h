#pragma once

#include <array>
#include <cstdint>

#include "MathUtil.h"
#include "SpriteManager.h"
#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/Shader.hpp>

namespace ECSEngine {

const int kMaxAnimationFrames = 8;

// How an entity is drawn. The sprite rectangle is relative to the entity location in the world.
// This is only drawn if the entity also has a LocationComponent.
//
// Layers: sprites are drawn from the lowest layer to the highest. Each layer has its own
// parallax factor, set on the SpriteSystem (e.g. far hills move slower than the gameplay layer).
//
// Animation: if frameCount > 1, SpriteSystem shows frames[0..frameCount-1] in turn, each for
// frameDelay frames (and copies the current one into textureID). With loop == false it stops on
// the last frame. Game code changes the animation by calling SetAnimation().
//
// Shader: drawn with this shader, or normally if nullptr. The pointer comes from the
// ShaderManager, which owns it and keeps it valid for the whole game (do not delete it).
struct SpriteComponent {
    SpriteID textureID = 0;  // sprite shown now (from the SpriteManager)
    Rect bounds{};           // where to draw, relative to the LocationComponent; the image is
                             // scaled to fill this rect
    bool worldSpace = true;  // If false, this sprite is drawn in screen space instead of world space
    int layer = 0;           // draw order; also picks the parallax factor (see SpriteSystem)
    sf::Shader* shader = nullptr;
    sf::Color color = sf::Color::White;  // multiplied with the image (alpha fades it out)
    bool flipX = false;                  // mirror left/right

    std::array<SpriteID, kMaxAnimationFrames> frames{};  // animation frames
    uint8_t frameCount = 0;   // 0 or 1 = not animated
    uint8_t frameDelay = 8;   // frames (1/60 s) each animation frame is shown
    uint8_t frameTimer = 0;   // counts up to frameDelay
    uint8_t currentFrame = 0;
    bool loop = true;

    // Starts a new animation (does nothing if it is already playing, so it can be called every
    // frame). The list must have 1..kMaxAnimationFrames sprites.
    template <size_t N>
    void SetAnimation(const std::array<SpriteID, N>& newFrames, uint8_t delay, bool looping = true) {
        static_assert(N >= 1 && N <= kMaxAnimationFrames, "bad number of animation frames");
        if (frameCount == N && frames[0] == newFrames[0] && frameDelay == delay) return;
        for (size_t i = 0; i < N; ++i) frames[i] = newFrames[i];
        frameCount = static_cast<uint8_t>(N);
        frameDelay = delay;
        frameTimer = 0;
        currentFrame = 0;
        loop = looping;
        textureID = frames[0];
    }
};

}  // namespace ECSEngine
