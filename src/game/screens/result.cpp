#include "game/screens/result.hpp"

#include <cmath>
#include <cstdio>
#include <utility>

#include <raylib.h>

#include "core/viewport.hpp"
#include "game/render/effects.hpp"
#include "game/render/hud.hpp"
#include "game/render/palette.hpp"
#include "game/render/palette_raylib.hpp"
#include "game/render/sprites.hpp"
#include "game/render/star.hpp"

namespace gridlock {

Result::Result(ResultSummary summary) : summary_(std::move(summary)), world_(summary_.level) {}

void Result::handleInput(const FrameInput& input) {
    lastMouseCanvasPos_ = input.mouseCanvasPos;

    if (input.quitRequested) {
        pendingRequest_ = ScreenRequest::ShowMenu;
        return;
    }

    const bool resetClicked = input.mouseLeftClicked && input.mouseCanvasPos.has_value() &&
                               render::hud::isOverResetButton(*input.mouseCanvasPos);
    if (input.resetRequested || resetClicked) {
        pendingRequest_ = ScreenRequest::RetryLevel;
        return;
    }
    if (input.confirmRequested) {
        pendingRequest_ = summary_.isLastLevel ? ScreenRequest::ShowMenu : ScreenRequest::NextLevel;
    }
}

void Result::step(const DriveInput&, double dt) { animTime_ += dt; }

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

    const int panelWidth = 320;
    const int panelHeight = summary_.isLastLevel ? 220 : 190;
    const int panelX = (kCanvasWidth - panelWidth) / 2;
    const int panelY = render::hud::kHeight + 30;
    DrawRectangle(panelX, panelY, panelWidth, panelHeight, render::toRaylib(render::kFieldSurround));
    DrawRectangleLines(panelX, panelY, panelWidth, panelHeight, render::toRaylib(render::kWhite));

    const int textX = panelX + 16;
    int y = panelY + 14;
    DrawText(summary_.level.name.c_str(), textX, y, 10, render::toRaylib(render::kWhite));
    y += 20;

    // Stars drawn at twice their native pixel size (see render/star.hpp) to stay readable.
    constexpr int kStarScale = kPixelsPerUnit;
    const int starSizePx = render::starPixels(render::StarSize::Large) * kStarScale;
    for (int i = 0; i < 3; ++i) {
        render::drawStar(textX + 4 + i * (starSizePx + 6), y, render::StarSize::Large, i < summary_.stars, kStarScale);
    }
    y += starSizePx + 12;

    char line[64];
    std::snprintf(line, sizeof line, "SCORE %d", summary_.score);
    DrawText(line, textX, y, 10, render::toRaylib(render::kWhite));
    y += 18;
    std::snprintf(line, sizeof line, "HITS %d", summary_.hits);
    DrawText(line, textX, y, 10, render::toRaylib(render::kWhite));
    y += 18;
    const int timeWhole = static_cast<int>(summary_.timeSeconds);
    const int parWhole = static_cast<int>(std::ceil(summary_.parTime));
    std::snprintf(line, sizeof line, "TIME %02d:%02d / %02d:%02d", timeWhole / 60, timeWhole % 60, parWhole / 60,
                  parWhole % 60);
    DrawText(line, textX, y, 10, render::toRaylib(render::kWhite));
    y += 24;

    if (summary_.isLastLevel) {
        std::snprintf(line, sizeof line, "TOTAL SCORE %lld", summary_.totalScore);
        DrawText(line, textX, y, 10, render::toRaylib(render::kFlashYellow));
        y += 22;
        DrawText("ENTER MENU    R RETRY", textX, y, 10, render::toRaylib(render::kWhite));
    } else {
        DrawText("ENTER NEXT    R RETRY", textX, y, 10, render::toRaylib(render::kWhite));
    }
    y += 18;
    DrawText("ESC MENU", textX, y, 10, render::toRaylib(render::kWhite));
}

ScreenRequest Result::consumeRequest() {
    const ScreenRequest request = pendingRequest_;
    pendingRequest_ = ScreenRequest::None;
    return request;
}

}  // namespace gridlock
