#pragma once

#include <optional>
#include <string>

#include "core/math.hpp"

namespace gridlock::render::hud {

inline constexpr int kHeight = 28;
// Only two sizes are used anywhere in the game (the default font is a 10px pixel font):
// kFontSize for primary readouts (the HUD's own numbers), kSecondaryFontSize for everything
// else (hints, panel body text, the floating penalty).
inline constexpr int kFontSize = 20;
inline constexpr int kSecondaryFontSize = 10;
// How long HITS keeps blinking and the floating penalty text stays visible after a hit.
inline constexpr double kHitFlashDuration = 0.6;

// Everything hud::draw needs for one frame. levelNumber is the 1-based position in the
// loaded level list.
struct HudState {
    int levelNumber = 1;
    int score = 0;
    int hits = 0;
    double timeSeconds = 0.0;
    double parTime = 0.0;
    // Seconds since the most recent hit, in [0, kHitFlashDuration); std::nullopt once that
    // has fully decayed (HITS then stops blinking).
    std::optional<double> hitFlashSeconds;
    // Current mouse position in canvas coordinates (see FrameInput::mouseCanvasPos), for the
    // [R] RESET hover highlight; std::nullopt hides the highlight.
    std::optional<Vec2> mouseCanvasPos;
};

struct ResetButtonBounds {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

// Canvas-pixel bounds of the clickable "[R] RESET" text at the bar's right edge.
ResetButtonBounds resetButtonBounds();

// Whether canvasPos (see FrameInput::mouseCanvasPos) falls within resetButtonBounds().
bool isOverResetButton(Vec2 canvasPos);

// Draws the HUD strip (see kHeight) at the top of the canvas.
void draw(const HudState& state);

// A small floating penalty text (e.g. "-100"), shown for kHitFlashDuration near a hit.
// canvasPos is where it is centered; tSinceHit in [0, kHitFlashDuration) drives a slight
// upward drift over that time.
void drawFloatingPenalty(Vec2 canvasPos, const std::string& text, double tSinceHit);

}  // namespace gridlock::render::hud
