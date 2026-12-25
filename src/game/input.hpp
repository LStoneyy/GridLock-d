#pragma once

#include "core/vehicle.hpp"

namespace gridlock {

// Edge-triggered ("just pressed") key actions, polled once per rendered frame. These are
// processed exactly once per frame regardless of how many (zero, one, or more) fixed
// simulation steps run inside that frame, since they are app-level actions rather than
// per-step simulation input.
struct FrameInput {
    bool quitRequested = false;
    bool toggleFullscreenRequested = false;
    bool resetRequested = false;
};

FrameInput pollFrameInput();

// Held-key ("is down") driving input, WASD and arrow keys both mapping to the same
// DriveInput (W/Up = throttle, S/Down = reverse, A/Left = left, D/Right = right). Polled once
// per fixed simulation step while no --drive script is active (see App); a --drive script
// overrides this with scripted input instead and this is not polled at all while it runs.
DriveInput pollDriveInput();

}  // namespace gridlock
