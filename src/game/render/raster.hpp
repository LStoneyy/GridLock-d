#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "core/math.hpp"
#include "game/render/palette.hpp"

// Raylib-free CPU pixel buffer. Every write lands exactly one Rgba per pixel -- there is no
// blending anywhere in this file, so a rendered frame can only ever show palette colours (see
// tests/test_sprites.cpp). A Raster doubles as a "sprite": a small Raster built once (see
// sprites.hpp) is itself the second argument to drawSprite below.

namespace gridlock::render {

class Raster {
public:
    Raster(int width, int height, Rgba fillColor = kTransparent);

    int width() const { return width_; }
    int height() const { return height_; }

    bool inBounds(int x, int y) const { return x >= 0 && y >= 0 && x < width_ && y < height_; }

    // Out-of-bounds is a no-op for set, and returns kTransparent for get.
    void set(int x, int y, Rgba color);
    Rgba get(int x, int y) const;

    void fill(Rgba color);

    const std::vector<Rgba>& pixels() const { return pixels_; }

private:
    int width_;
    int height_;
    std::vector<Rgba> pixels_;
};

// Calls visit(x, y, local) for every pixel of a width x height buffer whose centre lies inside
// box; local is that centre in the box's own unrotated frame. Edges count as inside.
template <typename Visit>
void forEachPixelIn(int width, int height, const Obb& box, Visit visit) {
    constexpr double kEdgeTolerance = 1e-9;
    double minX = box.center.x, maxX = box.center.x, minY = box.center.y, maxY = box.center.y;
    for (const Vec2& corner : box.corners()) {
        minX = std::min(minX, corner.x);
        maxX = std::max(maxX, corner.x);
        minY = std::min(minY, corner.y);
        maxY = std::max(maxY, corner.y);
    }
    const int x0 = std::max(0, static_cast<int>(std::floor(minX)));
    const int x1 = std::min(width - 1, static_cast<int>(std::ceil(maxX)));
    const int y0 = std::max(0, static_cast<int>(std::floor(minY)));
    const int y1 = std::min(height - 1, static_cast<int>(std::ceil(maxY)));
    const Vec2 axisX = Vec2{1.0, 0.0}.rotated(box.angle);
    const Vec2 axisY = Vec2{0.0, 1.0}.rotated(box.angle);
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            const Vec2 rel = Vec2{x + 0.5, y + 0.5} - box.center;
            const Vec2 local{rel.dot(axisX), rel.dot(axisY)};
            if (std::fabs(local.x) <= box.half.x + kEdgeTolerance && std::fabs(local.y) <= box.half.y + kEdgeTolerance) {
                visit(x, y, local);
            }
        }
    }
}

// Fills every destination pixel whose centre lies inside box (box is in dest's own pixel
// coordinates; angle follows the same convention as core/math.hpp's Obb, 0 = east, positive =
// clockwise). The box's own edges count as inside (<=), matching core/collision.hpp.
void filledOrientedBox(Raster& dest, const Obb& box, Rgba color);

// Stamps sprite onto dest, centred at centre (dest pixel coordinates) and rotated by angle
// (sprite pixel (0,0) is its top-left corner, i.e. sprite is drawn facing east at angle 0).
// For every destination pixel whose centre falls inside the rotated sprite, the *nearest*
// sprite texel (no interpolation, so no blending) is looked up by inverse-rotating that
// destination pixel's centre back into the sprite's own frame; a texel with alpha 0 (see
// palette.hpp's kTransparent) is skipped, leaving dest unchanged there.
void drawSprite(Raster& dest, const Raster& sprite, Vec2 centre, double angle);

}  // namespace gridlock::render
