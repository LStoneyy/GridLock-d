#include "game/canvas.hpp"

namespace gridlock {

Canvas::Canvas() {
    target_ = LoadRenderTexture(kCanvasWidth, kCanvasHeight);
    SetTextureFilter(target_.texture, TEXTURE_FILTER_POINT);
}

Canvas::~Canvas() {
    UnloadRenderTexture(target_);
}

void Canvas::drawTestPattern() {
    BeginTextureMode(target_);
    ClearBackground(DARKGRAY);

    // 1px border line around the whole canvas.
    DrawRectangleLines(0, 0, kCanvasWidth, kCanvasHeight, WHITE);

    // Two checkerboard areas of 1px squares, in different colour pairs.
    constexpr int kCheckerSize = 40;
    for (int y = 0; y < kCheckerSize; ++y) {
        for (int x = 0; x < kCheckerSize; ++x) {
            const bool even = (x + y) % 2 == 0;
            DrawPixel(8 + x, 20 + y, even ? WHITE : BLACK);
            DrawPixel(60 + x, 20 + y, even ? RED : BLUE);
        }
    }

    // A few solid-colour blocks.
    DrawRectangle(8, 70, 40, 20, GREEN);
    DrawRectangle(60, 70, 40, 20, ORANGE);
    DrawRectangle(112, 70, 40, 20, PURPLE);

    // 1px lines crossing the canvas, clear of the border.
    DrawLine(0, 110, kCanvasWidth - 1, 110, YELLOW);
    DrawLine(200, 1, 200, kCanvasHeight - 2, YELLOW);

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
