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

void Canvas::present(int windowWidth, int windowHeight) const {
    const Viewport viewport = computeViewport(windowWidth, windowHeight);
    ClearBackground(BLACK);

    // Render textures are stored bottom-up; flip the source rect's height to present it
    // right-side up. Dest size is an exact integer multiple of the source, so with point
    // filtering every canvas pixel maps to one unblended scale x scale block on screen.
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
