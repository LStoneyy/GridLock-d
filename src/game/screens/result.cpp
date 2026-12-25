#include "game/screens/result.hpp"

#include <cmath>
#include <cstdio>
#include <utility>

#include <raylib.h>

#include "core/viewport.hpp"
#include "game/render/hud.hpp"
#include "game/render/world.hpp"

namespace gridlock {

Result::Result(ResultSummary summary) : summary_(std::move(summary)) {}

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

void Result::step(const DriveInput&, double) {}

namespace {

// Simple pixel-shaped star placeholder: a filled vs. outlined diamond.
void drawStar(Vec2 center, bool filled) {
    const Color color = filled ? GOLD : Color{70, 70, 80, 255};
    constexpr float r = 5.0f;
    const Vector2 top{static_cast<float>(center.x), static_cast<float>(center.y - r)};
    const Vector2 right{static_cast<float>(center.x + r), static_cast<float>(center.y)};
    const Vector2 bottom{static_cast<float>(center.x), static_cast<float>(center.y + r)};
    const Vector2 left{static_cast<float>(center.x - r), static_cast<float>(center.y)};
    DrawTriangle(top, left, bottom, color);
    DrawTriangle(top, bottom, right, color);
    if (!filled) {
        const Color outline{140, 140, 150, 255};
        DrawTriangleLines(top, left, bottom, outline);
        DrawTriangleLines(top, bottom, right, outline);
    }
}

}  // namespace

void Result::draw(double) const {
    render::drawWorld(summary_.level, summary_.carBox);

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
    DrawRectangle(panelX, panelY, panelWidth, panelHeight, Color{20, 20, 28, 235});
    DrawRectangleLines(panelX, panelY, panelWidth, panelHeight, RAYWHITE);

    const int textX = panelX + 10;
    int y = panelY + 8;
    DrawText(summary_.level.name.c_str(), textX, y, 10, RAYWHITE);
    y += 14;

    for (int i = 0; i < 3; ++i) {
        drawStar(Vec2{static_cast<double>(textX + 6 + i * 16), static_cast<double>(y + 5)}, i < summary_.stars);
    }
    y += 16;

    char line[64];
    std::snprintf(line, sizeof line, "SCORE %d", summary_.score);
    DrawText(line, textX, y, 10, RAYWHITE);
    y += 12;
    std::snprintf(line, sizeof line, "HITS %d", summary_.hits);
    DrawText(line, textX, y, 10, RAYWHITE);
    y += 12;
    const int timeWhole = static_cast<int>(summary_.timeSeconds);
    const int parWhole = static_cast<int>(std::ceil(summary_.parTime));
    std::snprintf(line, sizeof line, "TIME %02d:%02d / %02d:%02d", timeWhole / 60, timeWhole % 60, parWhole / 60,
                  parWhole % 60);
    DrawText(line, textX, y, 10, RAYWHITE);
    y += 14;

    if (summary_.isLastLevel) {
        std::snprintf(line, sizeof line, "TOTAL SCORE %lld", summary_.totalScore);
        DrawText(line, textX, y, 10, GOLD);
        y += 14;
        DrawText("ENTER RESTART    R RETRY", textX, y, 10, RAYWHITE);
    } else {
        DrawText("ENTER NEXT    R RETRY", textX, y, 10, RAYWHITE);
    }
}

ScreenRequest Result::consumeRequest() {
    const ScreenRequest request = pendingRequest_;
    pendingRequest_ = ScreenRequest::None;
    return request;
}

}  // namespace gridlock
