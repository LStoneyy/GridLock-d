#include "game/render/raster.hpp"

#include <algorithm>
#include <cmath>

namespace gridlock::render {

Raster::Raster(int width, int height, Rgba fillColor)
    : width_(width), height_(height), pixels_(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), fillColor) {}

void Raster::set(int x, int y, Rgba color) {
    if (!inBounds(x, y)) return;
    pixels_[static_cast<std::size_t>(y) * width_ + x] = color;
}

Rgba Raster::get(int x, int y) const {
    if (!inBounds(x, y)) return kTransparent;
    return pixels_[static_cast<std::size_t>(y) * width_ + x];
}

void Raster::fill(Rgba color) {
    std::fill(pixels_.begin(), pixels_.end(), color);
}

void filledOrientedBox(Raster& dest, const Obb& box, Rgba color) {
    forEachPixelIn(dest.width(), dest.height(), box, [&](int x, int y, Vec2) { dest.set(x, y, color); });
}

void drawSprite(Raster& dest, const Raster& sprite, Vec2 centre, double angle) {
    const double halfDiag = 0.5 * std::sqrt(static_cast<double>(sprite.width()) * sprite.width() +
                                             static_cast<double>(sprite.height()) * sprite.height());
    const int x0 = std::max(0, static_cast<int>(std::floor(centre.x - halfDiag)));
    const int x1 = std::min(dest.width() - 1, static_cast<int>(std::ceil(centre.x + halfDiag)));
    const int y0 = std::max(0, static_cast<int>(std::floor(centre.y - halfDiag)));
    const int y1 = std::min(dest.height() - 1, static_cast<int>(std::ceil(centre.y + halfDiag)));

    const double spriteHalfW = sprite.width() / 2.0;
    const double spriteHalfH = sprite.height() / 2.0;

    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            const Vec2 rel = Vec2{x + 0.5, y + 0.5} - centre;
            // Inverse-rotate: sprite is authored at angle 0, so undo the destination angle to
            // land back in the sprite's own (east-facing) frame.
            const Vec2 local = rel.rotated(-angle);
            const int sx = static_cast<int>(std::floor(local.x + spriteHalfW));
            const int sy = static_cast<int>(std::floor(local.y + spriteHalfH));
            if (sx < 0 || sy < 0 || sx >= sprite.width() || sy >= sprite.height()) continue;
            const Rgba texel = sprite.get(sx, sy);
            if (texel.a == 0) continue;
            dest.set(x, y, texel);
        }
    }
}

}  // namespace gridlock::render
