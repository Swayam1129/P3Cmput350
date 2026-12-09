#pragma once

#include "MathUtil.h"

namespace ECSEngine {

// Where an entity goes back to when it touches something damaging (spikes) or falls out of the level.
struct RespawnComponent {
    Point2D loc;     // [world] top-left location to respawn at (checkpoints move it)
    int deaths = 0;  // times the entity was sent back (the game turns this into lost lives)
};

}  // namespace ECSEngine
