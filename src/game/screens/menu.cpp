#include "game/screens/menu.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdio>

#include <raylib.h>

#include "core/level_grid.hpp"
#include "core/viewport.hpp"
#include "game/render/palette.hpp"
#include "game/render/palette_raylib.hpp"
#include "game/render/star.hpp"

namespace gridlock {

namespace {

constexpr int kCellW = 112;
constexpr int kCellH = 48;
constexpr int kGap = 10;
constexpr int kGridWidth = kGridCols * kCellW + (kGridCols - 1) * kGap;    // 600
constexpr int kGridHeight = kGridRows * kCellH + (kGridRows - 1) * kGap;   // 222
constexpr int kGridX = (kCanvasWidth - kGridWidth) / 2;
constexpr int kGridY = 40;
constexpr int kTitleY = 8;
constexpr int kNameY = kGridY + kGridHeight + 6;
constexpr int kPageY = kNameY + 26;
constexpr int kSettingsY = kPageY + 22;
constexpr int kSettingsHeight = 24;
constexpr int kHintY = kSettingsY + kSettingsHeight + 6;

// Stars are drawn at twice their native pixel size (see render/star.hpp) to stay readable on
// the larger canvas.
constexpr int kStarScale = kPixelsPerUnit;
constexpr int kStarStep = render::starPixels(render::StarSize::Large) * kStarScale + 4;

struct Rect {
    int x, y, w, h;
};

bool contains(const Rect& r, Vec2 p) {
    return p.x >= r.x && p.x < r.x + r.w && p.y >= r.y && p.y < r.y + r.h;
}

Rect cellRect(int row, int col) {
    return Rect{kGridX + col * (kCellW + kGap), kGridY + row * (kCellH + kGap), kCellW, kCellH};
}

// Prev/next page arrow hit boxes, flanking the page indicator line.
Rect prevArrowRect() { return Rect{kCanvasWidth / 2 - 100, kPageY - 4, 28, 26}; }
Rect nextArrowRect() { return Rect{kCanvasWidth / 2 + 72, kPageY - 4, 28, 26}; }

Rect settingsButtonRect() {
    const int width = MeasureText("SETTINGS", 20) + 24;
    return Rect{(kCanvasWidth - width) / 2, kSettingsY, width, kSettingsHeight};
}

std::optional<std::size_t> cellAt(Vec2 pos, std::size_t page, std::size_t n) {
    for (int row = 0; row < kGridRows; ++row) {
        for (int col = 0; col < kGridCols; ++col) {
            if (contains(cellRect(row, col), pos)) return gridIndexAt(page, row, col, n);
        }
    }
    return std::nullopt;
}

// Greedy truncation with an ellipsis so a long level name never overlaps its neighbours.
std::string truncate(const std::string& text, int maxWidth, int fontSize) {
    if (MeasureText(text.c_str(), fontSize) <= maxWidth) return text;
    std::string result = text;
    while (!result.empty() && MeasureText((result + "...").c_str(), fontSize) > maxWidth) {
        // Whole UTF-8 characters only: drop the continuation bytes together with their lead byte.
        while (result.size() > 1 && (static_cast<unsigned char>(result.back()) & 0xC0) == 0x80) result.pop_back();
        result.pop_back();
    }
    return result.empty() ? result : result + "...";
}

void drawCenteredText(const std::string& text, int y, int fontSize, Color color) {
    const int width = MeasureText(text.c_str(), fontSize);
    DrawText(text.c_str(), (kCanvasWidth - width) / 2, y, fontSize, color);
}

}  // namespace

Menu::Menu(const std::vector<Level>& levels, const Progress& progress, std::size_t initialIndex)
    : levels_(levels) {
    entries_.reserve(levels.size());
    for (const Level& level : levels) {
        Entry entry;
        entry.name = level.name;
        const std::optional<LevelResult> best = progress.best(level.id);
        entry.done = best.has_value();
        entry.stars = best.has_value() ? best->stars : 0;
        entries_.push_back(std::move(entry));
    }
    select(entries_.empty() ? 0 : std::min(initialIndex, entries_.size() - 1));
}

void Menu::select(std::size_t index) {
    selected_ = index;
    page_ = gridPageOf(index, entries_.size());
}

void Menu::handleInput(const FrameInput& input) {
    if (input.quitRequested) {
        pendingRequest_ = ScreenRequest::Quit;
        return;
    }

    if (input.settingsRequested) {
        pendingRequest_ = ScreenRequest::ShowSettings;
        return;
    }

    const std::size_t n = entries_.size();
    if (input.moveDownRequested) {
        if (!settingsSelected_) {
            const std::size_t moved = n > 0 ? gridMoveDown(selected_, n) : selected_;
            if (n == 0 || moved == selected_) {
                settingsSelected_ = true;
            } else {
                select(moved);
            }
        }
    }
    if (input.moveUpRequested) {
        if (settingsSelected_) {
            settingsSelected_ = false;
        } else if (n > 0) {
            select(gridMoveUp(selected_, n));
        }
    }
    if (!settingsSelected_ && n > 0) {
        if (input.moveLeftRequested) select(gridMoveLeft(selected_, n));
        if (input.moveRightRequested) select(gridMoveRight(selected_, n));
        if (input.pageUpRequested) select(gridPreviousPage(selected_, n));
        if (input.pageDownRequested) select(gridNextPage(selected_, n));
    }

    // Hover selects, but only on an actual mouse move -- a resting mouse must not override
    // a keyboard-made selection (see specs/08-menue-fortschritt-paket.md).
    const bool mouseMoved = input.mouseCanvasPos.has_value() &&
                             (!lastMouseCanvasPos_.has_value() || input.mouseCanvasPos->x != lastMouseCanvasPos_->x ||
                              input.mouseCanvasPos->y != lastMouseCanvasPos_->y);
    if (mouseMoved) {
        const Vec2 pos = *input.mouseCanvasPos;
        if (contains(settingsButtonRect(), pos)) {
            settingsSelected_ = true;
        } else if (n > 0) {
            if (const auto hovered = cellAt(pos, page_, n)) {
                settingsSelected_ = false;
                select(*hovered);
            }
        }
    }
    lastMouseCanvasPos_ = input.mouseCanvasPos;

    if (input.mouseLeftClicked && input.mouseCanvasPos.has_value()) {
        const Vec2 pos = *input.mouseCanvasPos;
        if (contains(settingsButtonRect(), pos)) {
            pendingRequest_ = ScreenRequest::ShowSettings;
            return;
        }
        if (n > 0) {
            if (const auto hovered = cellAt(pos, page_, n)) {
                settingsSelected_ = false;
                select(*hovered);
                pendingRequest_ = ScreenRequest::StartLevel;
                return;
            }
        }
        const std::size_t pages = gridPageCount(n);
        if (pages > 1 && contains(prevArrowRect(), pos)) {
            select(gridPreviousPage(selected_, n));
        } else if (pages > 1 && contains(nextArrowRect(), pos)) {
            select(gridNextPage(selected_, n));
        }
        return;
    }

    if (input.confirmRequested) {
        if (settingsSelected_) {
            pendingRequest_ = ScreenRequest::ShowSettings;
        } else if (n > 0) {
            pendingRequest_ = ScreenRequest::StartLevel;
        }
    }
}

void Menu::step(const DriveInput&, double dt) { animTime_ += dt; }

void Menu::draw(double) const {
    ClearBackground(render::toRaylib(render::kBlack));
    if (!levels_.empty()) {
        if (!backdrop_.has_value() || backdropIndex_ != selected_) {
            backdrop_.emplace(levels_[selected_]);
            backdropIndex_ = selected_;
        }
        render::CarVisual car;
        car.pose = levels_[selected_].start;
        backdrop_->draw(animTime_, car, render::SparkSystem{});
        DrawRectangle(0, 0, kCanvasWidth, kCanvasHeight, Color{12, 12, 14, 110});
    }
    DrawRectangle(0, 0, kCanvasWidth, kGridY - 8, render::toRaylib(render::kFieldSurround));
    DrawRectangle(0, kNameY - 4, kCanvasWidth, kCanvasHeight - kNameY + 4, render::toRaylib(render::kFieldSurround));
    drawCenteredText("GRIDLOCK'D", kTitleY, 20, render::toRaylib(render::kWhite));

    const std::size_t n = entries_.size();
    if (n == 0) {
        drawCenteredText("NO LEVELS", kNameY, 20, render::toRaylib(render::kWhite));
    } else {
        for (int row = 0; row < kGridRows; ++row) {
            for (int col = 0; col < kGridCols; ++col) {
                const Rect rect = cellRect(row, col);
                const std::optional<std::size_t> index = gridIndexAt(page_, row, col, n);
                if (!index.has_value()) continue;

                const bool isSelected = !settingsSelected_ && *index == selected_;
                const Entry& entry = entries_[*index];
                const Color background = render::toRaylib(entry.done ? render::kAsphaltGrain : render::kFieldSurround);
                DrawRectangle(rect.x, rect.y, rect.w, rect.h, background);
                DrawRectangleLines(rect.x, rect.y, rect.w, rect.h, render::toRaylib(render::kWallEdge));

                char number[16];
                std::snprintf(number, sizeof number, "%d", static_cast<int>(*index) + 1);
                DrawText(number, rect.x + 8, rect.y + 6, 20, render::toRaylib(render::kWhite));

                const int starSizePx = render::starPixels(render::StarSize::Large) * kStarScale;
                const int starsWidth = 3 * kStarStep - (kStarStep - starSizePx);
                const int starsX = rect.x + rect.w - starsWidth - 8;
                const int starsY = rect.y + rect.h - starSizePx - 8;
                for (int s = 0; s < 3; ++s) {
                    render::drawStar(starsX + s * kStarStep, starsY, render::StarSize::Large, s < entry.stars,
                                      kStarScale);
                }

                if (isSelected) {
                    // Twice as thick as any other line, so it reads without colour as well.
                    DrawRectangleLines(rect.x - 2, rect.y - 2, rect.w + 4, rect.h + 4, render::toRaylib(render::kWhite));
                    DrawRectangleLines(rect.x - 4, rect.y - 4, rect.w + 8, rect.h + 8, render::toRaylib(render::kWhite));
                }
            }
        }

        const std::string name = truncate(entries_[selected_].name, kCanvasWidth - 40, 20);
        drawCenteredText(name, kNameY, 20, render::toRaylib(render::kWhite));

        const std::size_t pages = gridPageCount(n);
        if (pages > 1) {
            char pageText[48];
            std::snprintf(pageText, sizeof pageText, "%zu/%zu", page_ + 1, pages);
            drawCenteredText(pageText, kPageY, 20, render::toRaylib(render::kWhite));
            DrawText("<", prevArrowRect().x + 8, kPageY, 20, render::toRaylib(render::kWhite));
            DrawText(">", nextArrowRect().x + 8, kPageY, 20, render::toRaylib(render::kWhite));
        }
    }

    const Rect settingsRect = settingsButtonRect();
    DrawRectangle(settingsRect.x, settingsRect.y, settingsRect.w, settingsRect.h, render::toRaylib(render::kFieldSurround));
    DrawRectangleLines(settingsRect.x, settingsRect.y, settingsRect.w, settingsRect.h, render::toRaylib(render::kWallEdge));
    if (settingsSelected_) {
        DrawRectangleLines(settingsRect.x - 2, settingsRect.y - 2, settingsRect.w + 4, settingsRect.h + 4,
                            render::toRaylib(render::kWhite));
    }
    DrawText("SETTINGS", settingsRect.x + 12, settingsRect.y + 3, 20, render::toRaylib(render::kWhite));

    drawCenteredText("ARROWS SELECT    ENTER START    ESC QUIT    O SETTINGS", kHintY, 10, render::toRaylib(render::kWallTop));
}

ScreenRequest Menu::consumeRequest() {
    const ScreenRequest request = pendingRequest_;
    pendingRequest_ = ScreenRequest::None;
    return request;
}

}  // namespace gridlock
