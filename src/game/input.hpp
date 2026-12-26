#pragma once

#include <optional>

#include "core/math.hpp"
#include "core/vehicle.hpp"
#include "core/viewport.hpp"

namespace gridlock {

// Edge-triggered ("just pressed") key/mouse actions, polled once per rendered frame. These
// are processed exactly once per frame regardless of how many (zero, one, or more) fixed
// simulation steps run inside that frame, since they are app-level actions rather than
// per-step simulation input.
struct FrameInput {
    bool quitRequested = false;
    bool toggleFullscreenRequested = false;
    bool resetRequested = false;
    // Enter, numpad Enter or Space.
    bool confirmRequested = false;
    // Arrow keys or WASD, just pressed; used by the Menu screen to move the level
    // selection one cell (see core/level_grid.hpp). Held-key repeat is not implemented
    // (optional per spec), so a held key moves the selection once per press.
    bool moveLeftRequested = false;
    bool moveRightRequested = false;
    bool moveUpRequested = false;
    bool moveDownRequested = false;
    // PageUp/PageDown, just pressed; used by the Menu screen to flip a page.
    bool pageUpRequested = false;
    bool pageDownRequested = false;
    // O, just pressed; the Menu's shortcut to the settings screen.
    bool settingsRequested = false;
    // Left mouse button pressed this frame, regardless of where the cursor is.
    bool mouseLeftClicked = false;
    // Current mouse position in canvas pixel coordinates, converted through the active
    // viewport (see core/viewport.hpp); std::nullopt while the mouse sits outside the scaled
    // canvas (the letterbox border).
    std::optional<Vec2> mouseCanvasPos;
};

// scalingMode must match whatever the Canvas is presented with this frame (see
// game/canvas.hpp), so the mouse position is converted through the same viewport.
FrameInput pollFrameInput(ScalingMode scalingMode = ScalingMode::Integer);

// Held-key ("is down") driving input, WASD and arrow keys both mapping to the same
// DriveInput (W/Up = throttle, S/Down = reverse, A/Left = left, D/Right = right). Polled once
// per rendered frame while no --drive script is active (see App); a --drive script
// overrides this with scripted input instead and this is not polled at all while it runs.
DriveInput pollDriveInput();

}  // namespace gridlock
