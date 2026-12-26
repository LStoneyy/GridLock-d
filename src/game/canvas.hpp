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

    // Makes the canvas the active render target; raylib draw calls between this and end()
    // land on the canvas, in canvas pixel coordinates.
    void begin() const;
    void end() const;

    // Blits the canvas onto the currently active framebuffer, centered and scaled (see
    // core/viewport.hpp's ScalingMode). windowWidth/windowHeight must be the real
    // framebuffer size (GetRenderWidth/Height).
    void present(int windowWidth, int windowHeight, ScalingMode mode = ScalingMode::Integer) const;

private:
    RenderTexture2D target_;
};

}  // namespace gridlock
