#pragma once

#include "Entity.h"
#include "MathUtil.h"
#include "SpriteManager.h"

// Components that only this game uses (the engine does not know about them).

namespace Game {

using ECSEngine::EntityID;
using ECSEngine::Point2D;
using ECSEngine::Rect;
using ECSEngine::SpriteID;

// The player's game state (lives, gems, timers). Only the player entity has one.
struct PlayerComponent {
    int lives = 3;
    int gems = 0;
    int framesLeft = 0;      // time limit, in frames (60 per second)
    int invulnerable = 0;    // frames left where enemies cannot hurt the player
    int deathsSeen = 0;      // RespawnComponent::deaths already turned into lost lives
    int keys = 0;            // keys found (kKeysNeeded opens the exit)
    int hintFrames = 0;      // frames left to show the "exit is locked" message
    bool wasOnGround = true; // last frame, for landing dust
    bool won = false;
};

enum class EnemyKind { kSlime, kBee };

// An enemy. Slimes walk left and right between minX and maxX (and turn at walls).
// Bees fly a figure-8 around origin and ignore tiles.
struct EnemyComponent {
    EnemyKind kind = EnemyKind::kSlime;
    float speed = 1.5f;  // slimes: pixels per frame; bees: radians per frame
    float minX = 0.0f;   // [world] slime patrol limits for the location x
    float maxX = 0.0f;
    Point2D origin;      // [world] bee path center
    float phase = 0.0f;  // bee position on its path
    Rect hitbox;         // [relative to location] the part of the sprite that hurts / can be stomped
};

enum class PickupKind { kGem, kHeart, kKey };

// Something the player collects by touching it.
struct PickupComponent {
    PickupKind kind = PickupKind::kGem;
    Rect box;  // [relative to location]
};

// A flag that moves the player's respawn point when the player walks past it.
struct CheckpointComponent {
    bool reached = false;
};

// The flag at the end of the level.
struct GoalComponent {
    Rect box;  // [relative to location]
};

// Screen-space hearts that show the lives (heart i is shown if lives > i).
struct HeartComponent {
    int index = 0;
};

// Other HUD pieces that change with the game state.
struct HudComponent {
    enum Kind { kKeyIcon, kLockedHint };
    Kind kind = kKeyIcon;
    int index = 0;  // key icon i is bright once the player has more than i keys
};

}  // namespace Game
