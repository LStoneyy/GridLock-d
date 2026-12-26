#include "game/render/star.hpp"

#include <raylib.h>

#include "game/render/palette_raylib.hpp"

namespace gridlock::render {

namespace {

constexpr const char* kLarge[] = {
    "....#....", "....#....", "...###...", "#########", ".#######.",
    "..#####..", "..#####..", ".###.###.", ".#.....#.",
};
constexpr const char* kSmall[] = {
    "...#...", "...#...", "#######", ".#####.", "..###..", ".#####.", ".#...#.",
};

}  // namespace

void drawStar(int x, int y, StarSize size, bool filled, int pixelScale) {
    const int n = starPixels(size);
    const char* const* grid = size == StarSize::Small ? kSmall : kLarge;
    const auto on = [&](int px, int py) { return px >= 0 && py >= 0 && px < n && py < n && grid[py][px] == '#'; };
    const Color color = toRaylib(filled ? kFlashYellow : kTrim);
    for (int py = 0; py < n; ++py) {
        for (int px = 0; px < n; ++px) {
            if (!on(px, py)) continue;
            const bool inside = on(px - 1, py) && on(px + 1, py) && on(px, py - 1) && on(px, py + 1);
            if (!filled && inside) continue;
            if (pixelScale <= 1) {
                DrawPixel(x + px, y + py, color);
            } else {
                DrawRectangle(x + px * pixelScale, y + py * pixelScale, pixelScale, pixelScale, color);
            }
        }
    }
}

}  // namespace gridlock::render
