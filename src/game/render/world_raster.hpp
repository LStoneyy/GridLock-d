#pragma once

#include <vector>

#include "core/level.hpp"
#include "core/math.hpp"
#include "core/viewport.hpp"
#include "game/render/effects.hpp"
#include "game/render/palette.hpp"
#include "game/render/raster.hpp"
#include "game/render/sprites.hpp"

// Raylib-free: baking a level's static world once into a Raster, and compositing the live
// per-frame parts (exit arrow, player car, sparks) on top of a copy of it. See
// specs/07-pixel-art.md and game/render/world.hpp, which wraps this with the GPU texture.
// Kept separate from world.hpp/.cpp so it can be unit tested headlessly (see
// tests/test_sprites.cpp): baking the same level twice must give pixel-identical output.

namespace gridlock::render {

// Buffer size: the whole playfield area (see core/level.cpp's kFieldMaxWidth/kFieldMaxHeight,
// the largest a level is allowed to be), regardless of this level's own (possibly smaller)
// size.
inline constexpr int kFieldBufferWidth = 320 * kPixelsPerUnit;
inline constexpr int kFieldBufferHeight = 166 * kPixelsPerUnit;

// Where level's own content sits inside the kFieldBufferWidth x kFieldBufferHeight buffer:
// centered, rounded down to a whole pixel.
Vec2 fieldOffsetInBuffer(const Level& level);

struct BakedWorld {
    Raster pixels{kFieldBufferWidth, kFieldBufferHeight};
    // Parallel to pixels: true where a live shadow may be drawn (asphalt/exit ground), false
    // on a wall/parked-car top surface or outside a smaller-than-buffer level's own rect.
    std::vector<bool> ground = std::vector<bool>(static_cast<std::size_t>(kFieldBufferWidth) * kFieldBufferHeight, false);
};

// Bakes everything about level that never changes while it is being played: asphalt, cracks,
// parking markings, the exit zone, walls, parked cars and their shadows, and (for a level
// smaller than the buffer) the grass and kerb around it. Pure function of level: baking the
// same level twice gives pixel-identical output (see tests/test_sprites.cpp).
BakedWorld bakeStaticWorld(const Level& level);

// Composites this frame's live parts onto frame, which must already be a copy of
// baked.pixels (see game/render/world.cpp): the animated exit arrow (stepped by
// animTimeSeconds, see specs/07-pixel-art.md), the player's car (shadow, body, lights,
// steered wheels, bright outline) at visual, the start marker while visual.waiting, and every
// alive spark.
void drawFrame(Raster& frame, const BakedWorld& baked, const Level& level, double animTimeSeconds,
               const CarVisual& visual, const SparkSystem& sparks);

}  // namespace gridlock::render
