#include "core/viewport.hpp"

#include <algorithm>
#include <cmath>

namespace gridlock {

Viewport computeViewport(int windowWidth, int windowHeight, ScalingMode mode) {
    const double scaleX = static_cast<double>(windowWidth) / kCanvasWidth;
    const double scaleY = static_cast<double>(windowHeight) / kCanvasHeight;
    const double scale =
        mode == ScalingMode::Integer ? std::max(1.0, std::floor(std::min(scaleX, scaleY))) : std::max(0.01, std::min(scaleX, scaleY));

    Viewport viewport;
    viewport.scale = scale;
    viewport.offsetX = (windowWidth - scale * kCanvasWidth) / 2.0;
    viewport.offsetY = (windowHeight - scale * kCanvasHeight) / 2.0;
    return viewport;
}

std::optional<Vec2> windowToCanvas(const Viewport& viewport, double windowX, double windowY) {
    const double canvasX = (windowX - viewport.offsetX) / viewport.scale;
    const double canvasY = (windowY - viewport.offsetY) / viewport.scale;
    if (canvasX < 0.0 || canvasY < 0.0 || canvasX >= kCanvasWidth || canvasY >= kCanvasHeight) {
        return std::nullopt;
    }
    return Vec2{canvasX, canvasY};
}

Vec2 canvasToWindow(const Viewport& viewport, double canvasX, double canvasY) {
    return Vec2{
        viewport.offsetX + canvasX * viewport.scale,
        viewport.offsetY + canvasY * viewport.scale,
    };
}

}  // namespace gridlock
