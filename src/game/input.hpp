#pragma once

namespace gridlock {

// Edge-triggered ("just pressed") key actions, polled once per rendered frame. These are
// processed exactly once per frame regardless of how many (zero, one, or more) fixed
// simulation steps run inside that frame, since they are app-level actions rather than
// per-step simulation input.
struct FrameInput {
    bool quitRequested = false;
    bool toggleFullscreenRequested = false;
};

FrameInput pollFrameInput();

}  // namespace gridlock
