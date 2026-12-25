#include "game/input.hpp"

#include <raylib.h>

namespace gridlock {

FrameInput pollFrameInput() {
    FrameInput input;
    // Esc quits the game in this phase; later phases repurpose it as "back" (see App ctor).
    input.quitRequested = IsKeyPressed(KEY_ESCAPE);
    input.toggleFullscreenRequested = IsKeyPressed(KEY_F11);
    return input;
}

}  // namespace gridlock
