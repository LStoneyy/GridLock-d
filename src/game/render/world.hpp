#pragma once

#include "core/level.hpp"
#include "core/math.hpp"

namespace gridlock::render {

// Canvas pixel height of the HUD strip above the playfield (see render/hud.hpp); world and
// hud share this constant so they always agree on where the playfield starts.
inline constexpr double kPlayfieldOffsetY = 14.0;

// Where a level's own (possibly smaller than the playfield) content is drawn: centered,
// rounded down to a whole pixel so the level never straddles a half pixel.
Vec2 fieldOffset(const Level& level);

// Draws the playfield background, exit zone, walls and parked cars for level, plus the
// player's car at carBox (level-local coordinates; callers interpolate or freeze it
// themselves, see game/screens/play.cpp and result.cpp).
void drawWorld(const Level& level, const Obb& carBox);

}  // namespace gridlock::render
