#pragma once

namespace gridlock::render {

// Pixel star for the result panel (Large, 9x9) and the menu cells (Small, 7x7). An earned star
// is filled, a missed one only an outline, so they differ without colour too.
enum class StarSize { Small, Large };

inline constexpr int starPixels(StarSize size) { return size == StarSize::Small ? 7 : 9; }

// (x, y) is the top-left canvas pixel.
void drawStar(int x, int y, StarSize size, bool filled);

}  // namespace gridlock::render
