#include "game/canvas.hpp"

namespace gridlock {

Canvas::Canvas() {
    target_ = LoadRenderTexture(kCanvasWidth, kCanvasHeight);
    SetTextureFilter(target_.texture, TEXTURE_FILTER_POINT);
}

Canvas::~Canvas() {
    UnloadRenderTexture(target_);
}

void Canvas::begin() const {
    BeginTextureMode(target_);
}

void Canvas::end() const {
    EndTextureMode();
}

void Canvas::present(int windowWidth, int windowHeight, ScalingMode mode) const {
    const Viewport viewport = computeViewport(windowWidth, windowHeight, mode);
    ClearBackground(BLACK);

    // Render textures are stored bottom-up; flip the source rect's height to present it
    // right-side up. With point filtering every canvas pixel maps to one unblended, sharp
    // (scale x scale, possibly fractional in Fit mode) block on screen.
    const Rectangle source{0.0f, 0.0f, static_cast<float>(kCanvasWidth), -static_cast<float>(kCanvasHeight)};
    const Rectangle dest{
        static_cast<float>(viewport.offsetX),
        static_cast<float>(viewport.offsetY),
        static_cast<float>(kCanvasWidth * viewport.scale),
        static_cast<float>(kCanvasHeight * viewport.scale),
    };
    DrawTexturePro(target_.texture, source, dest, Vector2{0.0f, 0.0f}, 0.0f, WHITE);
}

}  // namespace gridlock
