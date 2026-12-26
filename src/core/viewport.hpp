#pragma once

#include <optional>

#include "core/math.hpp"

namespace gridlock {

inline constexpr int kCanvasWidth = 640;
inline constexpr int kCanvasHeight = 360;

// Canvas pixels per level/world unit (see core/math.hpp); level data, physics and
// src/core geometry stay in world units, the game renders them at this many canvas pixels.
inline constexpr int kPixelsPerUnit = 2;

// How the fixed-size canvas is fitted into a window/framebuffer (see Settings::scaling).
// Integer: the largest whole multiple that still fits, centered (sharp, may letterbox).
// Fit: the largest multiple (fractional allowed) that still fits the 16:9 canvas aspect
// ratio, centered; still drawn with point filtering (see game/canvas.cpp), so pixels stay
// sharp blocks, just not always exactly the same screen size as each other.
enum class ScalingMode { Integer, Fit };

// How the fixed-size canvas is centered and scaled into a window/framebuffer.
struct Viewport {
    double scale = 1.0;
    double offsetX = 0.0;
    double offsetY = 0.0;
};

// Integer mode: scale = max(1, floor(min(windowWidth/640, windowHeight/360))).
// Fit mode: scale = min(windowWidth/640, windowHeight/360) (fractional allowed).
// Either way the result is centered in the window; any leftover space (the letterbox) is
// offsetX/offsetY on each side. windowWidth/Height must be the real framebuffer size, not
// window-manager logical size.
Viewport computeViewport(int windowWidth, int windowHeight, ScalingMode mode = ScalingMode::Integer);

// Converts window/framebuffer pixel coordinates to canvas pixel coordinates. Returns
// std::nullopt when the point falls outside the scaled canvas, including exactly on its edge
// (i.e. in the letterbox border).
std::optional<Vec2> windowToCanvas(const Viewport& viewport, double windowX, double windowY);

// Converts canvas pixel coordinates to window/framebuffer pixel coordinates.
Vec2 canvasToWindow(const Viewport& viewport, double canvasX, double canvasY);

}  // namespace gridlock
