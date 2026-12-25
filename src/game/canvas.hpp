#pragma once

#include <raylib.h>

#include "core/viewport.hpp"

namespace gridlock {

// Owns the low-resolution render target that the whole game draws into, and presents it to
// the real window, centered and scaled by an integer factor with point (nearest-neighbour)
// filtering, so every canvas pixel stays an exact, unblended block on screen.
class Canvas {
public:
    Canvas();
    ~Canvas();
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;

    // Draws a fixed test pattern (checkerboards, border lines, solid blocks) used to verify
    // sharp integer scaling. Non-goal for this phase: anything game-specific.
    void drawTestPattern();

    // Blits the canvas onto the currently active framebuffer, centered and scaled.
    // windowWidth/windowHeight must be the real framebuffer size (GetRenderWidth/Height).
    void present(int windowWidth, int windowHeight) const;

private:
    RenderTexture2D target_;
};

}  // namespace gridlock
