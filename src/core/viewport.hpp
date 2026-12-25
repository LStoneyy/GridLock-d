#pragma once

#include <optional>

#include "core/math.hpp"

namespace gridlock {

inline constexpr int kCanvasWidth = 320;
inline constexpr int kCanvasHeight = 180;

// How the fixed-size canvas is centered and integer-scaled into a window/framebuffer.
struct Viewport {
    int scale = 1;
    int offsetX = 0;
    int offsetY = 0;
};

// scale = max(1, floor(min(windowWidth/320, windowHeight/180))), centered in the window;
// any leftover space (the letterbox) is offsetX/offsetY on each side. windowWidth/Height
// must be the real framebuffer size, not window-manager logical size.
Viewport computeViewport(int windowWidth, int windowHeight);

// Converts window/framebuffer pixel coordinates to canvas pixel coordinates. Returns
// std::nullopt when the point falls outside the scaled canvas, including exactly on its edge
// (i.e. in the letterbox border).
std::optional<Vec2> windowToCanvas(const Viewport& viewport, double windowX, double windowY);

// Converts canvas pixel coordinates to window/framebuffer pixel coordinates.
Vec2 canvasToWindow(const Viewport& viewport, double canvasX, double canvasY);

}  // namespace gridlock
