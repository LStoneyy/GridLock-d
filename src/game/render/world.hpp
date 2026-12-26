#pragma once

#include "core/level.hpp"
#include "core/math.hpp"
#include "game/render/effects.hpp"
#include "game/render/sprites.hpp"
#include "game/render/world_raster.hpp"

#include <raylib.h>

namespace gridlock::render {

// Canvas pixel height of the HUD strip above the playfield; the same as render::hud::kHeight.
inline constexpr double kPlayfieldOffsetY = 14.0 * kPixelsPerUnit;

// Where a level's own (possibly smaller than the playfield) content is drawn, in canvas pixels:
// see world_raster.hpp's fieldOffsetInBuffer, shifted down by the HUD strip. A level position p
// is at p * kPixelsPerUnit + fieldOffset(level) on the canvas.
inline Vec2 fieldOffset(const Level& level) { return fieldOffsetInBuffer(level) + Vec2{0.0, kPlayfieldOffsetY}; }

// Bakes level's static world once (see world_raster.hpp) and uploads it as a point-filtered
// texture; every draw() call composites this frame's live parts (exit arrow, player car,
// sparks) onto a CPU copy of it and re-uploads that. Owns its own GPU texture (RAII,
// non-copyable); must be destroyed before the window closes, i.e. only ever held by a member
// declared after App's WindowGuard (see game/app.hpp/.cpp).
class WorldRenderer {
public:
    explicit WorldRenderer(const Level& level);
    ~WorldRenderer();
    WorldRenderer(const WorldRenderer&) = delete;
    WorldRenderer& operator=(const WorldRenderer&) = delete;

    void draw(double animTimeSeconds, const CarVisual& visual, const SparkSystem& sparks);

private:
    Level level_;
    BakedWorld baked_;
    Raster frame_;
    Texture2D texture_{};
};

}  // namespace gridlock::render
