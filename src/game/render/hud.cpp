#include "game/render/hud.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <raylib.h>

#include "core/viewport.hpp"
#include "game/render/palette.hpp"
#include "game/render/palette_raylib.hpp"

namespace gridlock::render::hud {

namespace {

// Left-aligned start x of each fixed column, chosen (and screenshot-verified, see
// specs/04-spielablauf-scoring-hud.md) to comfortably fit the worst case of every column
// before it -- "LV 100", "SCORE 1000", "HITS 99", "09:59/09:59" -- at kFontSize, with a few
// px of gap to spare. These never move regardless of the actual content.
constexpr int kLevelX = 4;
constexpr int kScoreX = 50;
constexpr int kHitsX = 118;
constexpr int kTimeX = 170;
constexpr int kRightMargin = 4;
constexpr int kTextY = 2;  // (kHeight - kFontSize) / 2, rounded down.

// All colours come from the one fixed palette (see render/palette.hpp); kFlashColorB,
// kOverParColor and kPenaltyColor intentionally share kTailBright (the same "something's
// wrong" red used for brake lights), and the hover highlight reuses kTrim.
const Color kBarBackground = toRaylib(kFieldSurround);
const Color kTextColor = toRaylib(kWhite);
const Color kOverParColor = toRaylib(kTailBright);
const Color kFlashColorA = toRaylib(kFlashYellow);
const Color kFlashColorB = toRaylib(kTailBright);
const Color kPenaltyColor = toRaylib(kTailBright);
const Color kHoverColor = toRaylib(kTrim);

int clampHits(int hits) { return std::min(hits, 99); }

std::string formatClock(double seconds) {
    if (seconds < 0.0) seconds = 0.0;
    int wholeSeconds = static_cast<int>(seconds);
    constexpr int kMax = 9 * 60 + 59;
    if (wholeSeconds > kMax) wholeSeconds = kMax;
    const int minutes = wholeSeconds / 60;
    const int secs = wholeSeconds % 60;
    char buf[16];
    std::snprintf(buf, sizeof buf, "%02d:%02d", minutes, secs);
    return buf;
}

}  // namespace

ResetButtonBounds resetButtonBounds() {
    const char* text = "[R] RESET";
    const int width = MeasureText(text, kFontSize);
    const int x = kCanvasWidth - kRightMargin - width;
    return ResetButtonBounds{x, kTextY - 1, width, kFontSize + 2};
}

bool isOverResetButton(Vec2 canvasPos) {
    const ResetButtonBounds b = resetButtonBounds();
    return canvasPos.x >= b.x && canvasPos.x < b.x + b.width && canvasPos.y >= b.y &&
           canvasPos.y < b.y + b.height;
}

void draw(const HudState& state) {
    DrawRectangle(0, 0, kCanvasWidth, kHeight, kBarBackground);
    // A 1px lower edge, so the bar reads as a distinct panel rather than a flat fill.
    DrawRectangle(0, kHeight - 1, kCanvasWidth, 1, toRaylib(kWallEdge));

    char buf[32];
    std::snprintf(buf, sizeof buf, "LV %02d", state.levelNumber);
    DrawText(buf, kLevelX, kTextY, kFontSize, kTextColor);

    std::snprintf(buf, sizeof buf, "SCORE %d", state.score);
    DrawText(buf, kScoreX, kTextY, kFontSize, kTextColor);

    bool flashOn = false;
    if (state.hitFlashSeconds.has_value()) {
        flashOn = std::fmod(*state.hitFlashSeconds, 0.2) < 0.1;
    }
    const Color hitsColor =
        state.hitFlashSeconds.has_value() ? (flashOn ? kFlashColorA : kFlashColorB) : kTextColor;
    std::snprintf(buf, sizeof buf, "HITS %d", clampHits(state.hits));
    DrawText(buf, kHitsX, kTextY, kFontSize, hitsColor);

    const double displayPar = std::ceil(state.parTime);
    const std::string clock = formatClock(state.timeSeconds) + "/" + formatClock(displayPar);
    const bool overPar = state.timeSeconds > state.parTime;
    DrawText(clock.c_str(), kTimeX, kTextY, kFontSize, overPar ? kOverParColor : kTextColor);

    const ResetButtonBounds reset = resetButtonBounds();
    const bool hovering = state.mouseCanvasPos.has_value() && isOverResetButton(*state.mouseCanvasPos);
    if (hovering) {
        DrawRectangle(reset.x - 2, reset.y, reset.width + 4, reset.height, kHoverColor);
    }
    DrawText("[R] RESET", reset.x, kTextY, kFontSize, kTextColor);
}

void drawFloatingPenalty(Vec2 canvasPos, const std::string& text, double tSinceHit) {
    const double drift = tSinceHit * 6.0;  // px, drifts upward over kHitFlashDuration
    const int width = MeasureText(text.c_str(), kFontSize);
    const int x = static_cast<int>(canvasPos.x) - width / 2;
    const int y = static_cast<int>(canvasPos.y - drift);
    DrawText(text.c_str(), x, y, kFontSize, kPenaltyColor);
}

}  // namespace gridlock::render::hud
