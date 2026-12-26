#include "game/screens/result.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <utility>

#include <raylib.h>

#include "core/viewport.hpp"
#include "game/render/effects.hpp"
#include "game/render/hud.hpp"
#include "game/render/palette.hpp"
#include "game/render/palette_raylib.hpp"
#include "game/render/sprites.hpp"

namespace gridlock {

Result::Result(ResultSummary summary) : summary_(std::move(summary)), world_(summary_.level) {}

void Result::handleInput(const FrameInput& input) {
    lastMouseCanvasPos_ = input.mouseCanvasPos;

    if (input.quitRequested) {
        pendingRequest_ = ScreenRequest::Quit;
        return;
    }

    const bool resetClicked = input.mouseLeftClicked && input.mouseCanvasPos.has_value() &&
                               render::hud::isOverResetButton(*input.mouseCanvasPos);
    if (input.resetRequested || resetClicked) {
        pendingRequest_ = ScreenRequest::RetryLevel;
        return;
    }
    if (input.confirmRequested) {
        pendingRequest_ = summary_.isLastLevel ? ScreenRequest::RestartRun : ScreenRequest::NextLevel;
    }
}

void Result::step(const DriveInput&, double dt) { animTime_ += dt; }

namespace {

constexpr int kStarSize = 9;
constexpr std::array<const char*, kStarSize> kStar = {
    "....#....", "....#....", "...###...", "#########", ".#######.",
    "..#####..", "..#####..", ".###.###.", ".#.....#.",
};

bool starPixel(int x, int y) {
    return x >= 0 && y >= 0 && x < kStarSize && y < kStarSize && kStar[static_cast<std::size_t>(y)][x] == '#';
}

// An earned star is filled, a missed one only an outline, so they differ without colour too.
void drawStar(Vec2 center, bool filled) {
    const int x0 = static_cast<int>(center.x) - kStarSize / 2;
    const int y0 = static_cast<int>(center.y) - kStarSize / 2;
    const Color color = render::toRaylib(filled ? render::kFlashYellow : render::kTrim);
    for (int y = 0; y < kStarSize; ++y) {
        for (int x = 0; x < kStarSize; ++x) {
            if (!starPixel(x, y)) continue;
            const bool inside = starPixel(x - 1, y) && starPixel(x + 1, y) && starPixel(x, y - 1) && starPixel(x, y + 1);
            if (filled || !inside) DrawPixel(x0 + x, y0 + y, color);
        }
    }
}

}  // namespace

void Result::draw(double) const {
    render::CarVisual visual;
    visual.pose = Pose{summary_.carBox.center, summary_.carBox.angle};
    visual.steer = 0.0;
    visual.braking = false;
    visual.reversing = false;
    world_.draw(animTime_, visual, render::SparkSystem{});

    render::hud::HudState hud;
    hud.levelNumber = summary_.levelNumber;
    hud.score = summary_.score;
    hud.hits = summary_.hits;
    hud.timeSeconds = summary_.timeSeconds;
    hud.parTime = summary_.parTime;
    hud.mouseCanvasPos = lastMouseCanvasPos_;
    render::hud::draw(hud);

    const int panelWidth = 180;
    const int panelHeight = summary_.isLastLevel ? 112 : 96;
    const int panelX = (kCanvasWidth - panelWidth) / 2;
    const int panelY = render::hud::kHeight + 18;
    DrawRectangle(panelX, panelY, panelWidth, panelHeight, render::toRaylib(render::kFieldSurround));
    DrawRectangleLines(panelX, panelY, panelWidth, panelHeight, render::toRaylib(render::kWhite));

    const int textX = panelX + 10;
    int y = panelY + 8;
    DrawText(summary_.level.name.c_str(), textX, y, 10, render::toRaylib(render::kWhite));
    y += 14;

    for (int i = 0; i < 3; ++i) {
        drawStar(Vec2{static_cast<double>(textX + 6 + i * 16), static_cast<double>(y + 5)}, i < summary_.stars);
    }
    y += 16;

    char line[64];
    std::snprintf(line, sizeof line, "SCORE %d", summary_.score);
    DrawText(line, textX, y, 10, render::toRaylib(render::kWhite));
    y += 12;
    std::snprintf(line, sizeof line, "HITS %d", summary_.hits);
    DrawText(line, textX, y, 10, render::toRaylib(render::kWhite));
    y += 12;
    const int timeWhole = static_cast<int>(summary_.timeSeconds);
    const int parWhole = static_cast<int>(std::ceil(summary_.parTime));
    std::snprintf(line, sizeof line, "TIME %02d:%02d / %02d:%02d", timeWhole / 60, timeWhole % 60, parWhole / 60,
                  parWhole % 60);
    DrawText(line, textX, y, 10, render::toRaylib(render::kWhite));
    y += 14;

    if (summary_.isLastLevel) {
        std::snprintf(line, sizeof line, "TOTAL SCORE %lld", summary_.totalScore);
        DrawText(line, textX, y, 10, render::toRaylib(render::kFlashYellow));
        y += 14;
        DrawText("ENTER RESTART    R RETRY", textX, y, 10, render::toRaylib(render::kWhite));
    } else {
        DrawText("ENTER NEXT    R RETRY", textX, y, 10, render::toRaylib(render::kWhite));
    }
}

ScreenRequest Result::consumeRequest() {
    const ScreenRequest request = pendingRequest_;
    pendingRequest_ = ScreenRequest::None;
    return request;
}

}  // namespace gridlock
