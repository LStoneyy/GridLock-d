#include "game/input.hpp"

#include <raylib.h>

#include "core/viewport.hpp"

namespace gridlock {

FrameInput pollFrameInput() {
    FrameInput input;
    // Esc quits the game in this phase; once a menu screen exists (phase 8) it means "back"
    // instead (see Screen's interface, which each screen is free to interpret its own way).
    input.quitRequested = IsKeyPressed(KEY_ESCAPE);
    input.toggleFullscreenRequested = IsKeyPressed(KEY_F11);
    input.resetRequested = IsKeyPressed(KEY_R);
    input.confirmRequested = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE);
    input.moveLeftRequested = IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A);
    input.moveRightRequested = IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D);
    input.moveUpRequested = IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W);
    input.moveDownRequested = IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S);
    input.pageUpRequested = IsKeyPressed(KEY_PAGE_UP);
    input.pageDownRequested = IsKeyPressed(KEY_PAGE_DOWN);
    input.mouseLeftClicked = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

    // GetMousePosition() is in logical window units; the viewport (and windowToCanvas) work
    // in real framebuffer units, which differ under a non-1 content/DPI scale factor. Scale
    // the mouse position up to framebuffer units before converting it through the viewport.
    const int renderWidth = GetRenderWidth();
    const int renderHeight = GetRenderHeight();
    const int screenWidth = GetScreenWidth();
    const int screenHeight = GetScreenHeight();
    const double scaleX = screenWidth > 0 ? static_cast<double>(renderWidth) / screenWidth : 1.0;
    const double scaleY = screenHeight > 0 ? static_cast<double>(renderHeight) / screenHeight : 1.0;

    const Vector2 mouse = GetMousePosition();
    const Viewport viewport = computeViewport(renderWidth, renderHeight);
    input.mouseCanvasPos = windowToCanvas(viewport, mouse.x * scaleX, mouse.y * scaleY);

    return input;
}

DriveInput pollDriveInput() {
    DriveInput input;
    input.throttle = IsKeyDown(KEY_W) || IsKeyDown(KEY_UP);
    input.reverse = IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN);
    input.left = IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT);
    input.right = IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT);
    return input;
}

}  // namespace gridlock
