#pragma once

namespace gridlock::render {

// Pixel star for the result panel (Large) and the menu cells (Small). An earned star is
// filled, a missed one only an outline, so they differ without colour too.
enum class StarSize { Small, Large };

inline constexpr int starPixels(StarSize size) { return size == StarSize::Small ? 7 : 9; }

// (x, y) is the top-left canvas pixel. pixelScale draws each of the star's own pixels as a
// pixelScale x pixelScale block, so the same small pixel-art grid can be shown larger (e.g.
// at the canvas's own kPixelsPerUnit) without new art; starPixels(size) * pixelScale gives
// the drawn footprint in canvas pixels.
void drawStar(int x, int y, StarSize size, bool filled, int pixelScale = 1);

}  // namespace gridlock::render
