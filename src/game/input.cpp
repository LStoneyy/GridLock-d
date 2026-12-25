#include "game/input.hpp"

#include <raylib.h>

namespace gridlock {

FrameInput pollFrameInput() {
    FrameInput input;
    // Esc quits the game in this phase; later phases repurpose it as "back" (see App ctor).
    input.quitRequested = IsKeyPressed(KEY_ESCAPE);
    input.toggleFullscreenRequested = IsKeyPressed(KEY_F11);
    input.resetRequested = IsKeyPressed(KEY_R);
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
