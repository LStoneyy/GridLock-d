#include "game/screens/settings_screen.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

#include <raylib.h>

#include "core/display_options.hpp"
#include "core/viewport.hpp"
#include "game/render/palette.hpp"
#include "game/render/palette_raylib.hpp"

namespace gridlock {

namespace {

constexpr double kConfirmSeconds = 10.0;
constexpr double kMessageSeconds = 4.0;

constexpr int kTitleY = 12;
constexpr int kRowsTop = 48;
constexpr int kRowHeight = 27;
constexpr int kRowFont = 20;
constexpr int kLabelX = 40;
constexpr int kValueCenterX = 450;
constexpr int kArrowGap = 140;  // distance from value center to each arrow's own center
constexpr int kDescriptionY = kRowsTop + SettingsScreen::kRowCount * kRowHeight + 6;

const char* modeLabel(DisplayMode mode) {
    switch (mode) {
        case DisplayMode::Window: return "WINDOW";
        case DisplayMode::Borderless: return "BORDERLESS";
        case DisplayMode::Fullscreen: return "FULLSCREEN";
    }
    return "WINDOW";
}

std::string rowLabel(SettingsScreen::Row row) {
    switch (row) {
        case SettingsScreen::Row::DisplayMode: return "DISPLAY MODE";
        case SettingsScreen::Row::Resolution: return "RESOLUTION";
        case SettingsScreen::Row::RefreshRate: return "REFRESH RATE";
        case SettingsScreen::Row::Apply: return "APPLY";
        case SettingsScreen::Row::Scaling: return "SCALING";
        case SettingsScreen::Row::FpsLimit: return "FPS LIMIT";
        case SettingsScreen::Row::Vsync: return "VSYNC";
        case SettingsScreen::Row::ShowFps: return "SHOW FPS";
        case SettingsScreen::Row::ResetDefaults: return "RESET TO DEFAULTS";
        case SettingsScreen::Row::Back: return "BACK";
    }
    return "";
}

std::string rowDescription(SettingsScreen::Row row) {
    switch (row) {
        case SettingsScreen::Row::DisplayMode: return "WINDOW, BORDERLESS, OR EXCLUSIVE FULLSCREEN";
        case SettingsScreen::Row::Resolution: return "WINDOW SIZE, OR FULLSCREEN RESOLUTION";
        case SettingsScreen::Row::RefreshRate: return "FULLSCREEN REFRESH RATE";
        case SettingsScreen::Row::Apply: return "APPLIES DISPLAY MODE, RESOLUTION AND REFRESH RATE";
        case SettingsScreen::Row::Scaling: return "PIXEL PERFECT: ALL PIXELS EQUALLY BIG.  FILL: AS LARGE AS THE WINDOW ALLOWS";
        case SettingsScreen::Row::FpsLimit: return "CAPS THE FRAME RATE (THE SIMULATION STAYS AT 120 HZ)";
        case SettingsScreen::Row::Vsync: return "SYNCS FRAMES TO THE DISPLAY'S REFRESH";
        case SettingsScreen::Row::ShowFps: return "SHOWS A SMALL FRAME RATE COUNTER";
        case SettingsScreen::Row::ResetDefaults: return "RESTORES EVERY SETTING ABOVE";
        case SettingsScreen::Row::Back: return "RETURNS TO THE MENU";
    }
    return "";
}

template <typename T>
T nearestOption(const std::vector<T>& options, T current) {
    if (options.empty()) return current;
    const auto it = std::lower_bound(options.begin(), options.end(), current);
    if (it == options.end()) return options.back();
    return *it;
}

struct Rect {
    int x, y, w, h;
};

bool contains(const Rect& r, Vec2 p) {
    return p.x >= r.x && p.x < r.x + r.w && p.y >= r.y && p.y < r.y + r.h;
}

Rect rowRect(int index) { return Rect{0, kRowsTop + index * kRowHeight, kCanvasWidth, kRowHeight}; }
Rect leftArrowRect(int index) { return Rect{kValueCenterX - kArrowGap - 10, kRowsTop + index * kRowHeight + 2, 20, 20}; }
Rect rightArrowRect(int index) { return Rect{kValueCenterX + kArrowGap - 10, kRowsTop + index * kRowHeight + 2, 20, 20}; }

}  // namespace

SettingsScreen::SettingsScreen(SettingsFile& file, Display& display) : file_(file), display_(display) {
    display_.refreshMonitorInfo();
    pending_ = file_.settings();
}

bool SettingsScreen::rowDimmed(Row row) const {
    switch (row) {
        case Row::Resolution: return pending_.mode == DisplayMode::Borderless;
        case Row::RefreshRate: return pending_.mode != DisplayMode::Fullscreen;
        case Row::Apply: return !applyPending();
        default: return false;
    }
}

bool SettingsScreen::applyPending() const {
    const Settings& applied = file_.settings();
    return pending_.mode != applied.mode || pending_.width != applied.width || pending_.height != applied.height ||
           pending_.refreshRate != applied.refreshRate;
}

void SettingsScreen::moveSelection(int direction) {
    int index = static_cast<int>(selected_) + direction;
    if (index < 0) index = 0;
    if (index >= kRowCount) index = kRowCount - 1;
    selected_ = static_cast<Row>(index);
}

void SettingsScreen::stepDisplayMode(int direction) {
    int idx = (static_cast<int>(pending_.mode) + direction) % 3;
    if (idx < 0) idx += 3;
    pending_.mode = static_cast<DisplayMode>(idx);
    // Propose what is applied already, else the display's own mode or the default window size.
    const Settings& applied = file_.settings();
    if (pending_.mode == applied.mode) {
        pending_.width = applied.width;
        pending_.height = applied.height;
        pending_.refreshRate = applied.refreshRate;
    } else if (pending_.mode == DisplayMode::Fullscreen) {
        const auto wh = nearestOption(fullscreenResolutionOptions(display_.videoModes()),
                                      std::make_pair(display_.desktopWidth(), display_.desktopHeight()));
        pending_.width = wh.first;
        pending_.height = wh.second;
        pending_.refreshRate = kDisplayDefaultRefreshRate;
    } else if (pending_.mode == DisplayMode::Window) {
        const Settings defaults;
        const auto wh = nearestOption(windowSizeOptions(display_.desktopWidth(), display_.desktopHeight()),
                                      std::make_pair(defaults.width, defaults.height));
        pending_.width = wh.first;
        pending_.height = wh.second;
    }
}

void SettingsScreen::stepResolution(int direction) {
    if (pending_.mode == DisplayMode::Fullscreen) {
        const auto options = fullscreenResolutionOptions(display_.videoModes());
        const auto next = stepOption(options, std::make_pair(pending_.width, pending_.height), direction);
        pending_.width = next.first;
        pending_.height = next.second;
        const auto rates = refreshRateOptions(display_.videoModes(), pending_.width, pending_.height);
        pending_.refreshRate = nearestOption(rates, pending_.refreshRate);
    } else if (pending_.mode == DisplayMode::Window) {
        const auto options = windowSizeOptions(display_.desktopWidth(), display_.desktopHeight());
        const auto next = stepOption(options, std::make_pair(pending_.width, pending_.height), direction);
        pending_.width = next.first;
        pending_.height = next.second;
    }
}

void SettingsScreen::stepRefreshRate(int direction) {
    if (pending_.mode != DisplayMode::Fullscreen) return;
    const auto rates = refreshRateOptions(display_.videoModes(), pending_.width, pending_.height);
    pending_.refreshRate = stepOption(rates, pending_.refreshRate, direction);
}

void SettingsScreen::stepFpsLimit(int direction) {
    const auto options = fpsLimitOptions(display_.desktopRefreshRate());
    pending_.fpsLimit = stepOption(options, pending_.fpsLimit, direction);
    file_.settings().fpsLimit = pending_.fpsLimit;
    display_.setFpsLimit(pending_.fpsLimit);
    saveNow();
}

void SettingsScreen::doApply() {
    const Settings before = file_.settings();
    file_.setSettings(pending_);
    const bool ok = display_.apply(file_.settings());
    if (!ok) {
        // Fullscreen mode/resolution/refresh rate not actually available: Display::apply
        // already fell back to Borderless itself; mirror that in our own settings.
        pending_ = file_.settings();  // Display::apply doesn't touch width/height/refreshRate
        pending_.mode = DisplayMode::Borderless;
        file_.settings().mode = DisplayMode::Borderless;
        message_ = "REQUESTED MODE UNAVAILABLE, USING BORDERLESS";
        messageDeadlineSeconds_ = GetTime() + kMessageSeconds;
        saveNow();
        return;
    }
    if (pending_.mode == DisplayMode::Fullscreen) {
        // Saved only once confirmed (see confirmFullscreen/revertFullscreen).
        confirming_ = true;
        confirmDeadlineSeconds_ = GetTime() + kConfirmSeconds;
        preConfirmSettings_ = before;
    } else {
        saveNow();
    }
}

void SettingsScreen::doResetDefaults() {
    pending_ = Settings{};
    file_.setSettings(pending_);
    display_.apply(pending_);  // defaults are Window: never Fullscreen, no confirm needed
    saveNow();
}

void SettingsScreen::confirmFullscreen() {
    confirming_ = false;
    saveNow();
}

void SettingsScreen::revertFullscreen() {
    confirming_ = false;
    file_.setSettings(preConfirmSettings_);
    pending_ = preConfirmSettings_;
    display_.apply(file_.settings());
    // preConfirmSettings_ was already the persisted settings (Apply only saves after
    // confirmation), so there is nothing new to save here.
}

void SettingsScreen::saveNow() {
    std::string error;
    if (!file_.save(error)) {
        std::fprintf(stderr, "settings: could not save: %s\n", error.c_str());
    }
}

void SettingsScreen::activate(Row row, int direction) {
    switch (row) {
        case Row::DisplayMode: stepDisplayMode(direction); break;
        case Row::Resolution: stepResolution(direction); break;
        case Row::RefreshRate: stepRefreshRate(direction); break;
        case Row::Apply:
            if (!rowDimmed(Row::Apply)) doApply();
            break;
        case Row::Scaling:
            pending_.scaling = pending_.scaling == ScalingMode::Integer ? ScalingMode::Fit : ScalingMode::Integer;
            file_.settings().scaling = pending_.scaling;
            saveNow();
            break;
        case Row::FpsLimit: stepFpsLimit(direction); break;
        case Row::Vsync:
            pending_.vsync = !pending_.vsync;
            file_.settings().vsync = pending_.vsync;
            display_.setVsync(pending_.vsync);
            saveNow();
            break;
        case Row::ShowFps:
            pending_.showFps = !pending_.showFps;
            file_.settings().showFps = pending_.showFps;
            saveNow();
            break;
        case Row::ResetDefaults: doResetDefaults(); break;
        case Row::Back: pendingRequest_ = ScreenRequest::ShowMenu; break;
    }
}

void SettingsScreen::handleInput(const FrameInput& input) {
    // The countdown uses wall-clock time, not the fixed-step simulation clock (which pauses
    // while the window is unfocused, see game/app.cpp), so it keeps running regardless.
    if (confirming_ && GetTime() >= confirmDeadlineSeconds_) revertFullscreen();
    if (message_.has_value() && GetTime() >= messageDeadlineSeconds_) message_.reset();

    if (confirming_) {
        if (input.confirmRequested) confirmFullscreen();
        else if (input.quitRequested) revertFullscreen();
        return;
    }

    if (input.quitRequested) {
        pendingRequest_ = ScreenRequest::ShowMenu;  // pending display changes are dropped
        return;
    }

    if (input.moveUpRequested) moveSelection(-1);
    if (input.moveDownRequested) moveSelection(1);
    if (input.moveLeftRequested && !rowDimmed(selected_)) activate(selected_, -1);
    if (input.moveRightRequested && !rowDimmed(selected_)) activate(selected_, 1);
    if (input.confirmRequested && !rowDimmed(selected_)) activate(selected_, 1);

    const bool mouseMoved = input.mouseCanvasPos.has_value() &&
                             (!lastMouseCanvasPos_.has_value() || input.mouseCanvasPos->x != lastMouseCanvasPos_->x ||
                              input.mouseCanvasPos->y != lastMouseCanvasPos_->y);
    if (mouseMoved) {
        const Vec2 pos = *input.mouseCanvasPos;
        for (int i = 0; i < kRowCount; ++i) {
            if (contains(rowRect(i), pos)) selected_ = static_cast<Row>(i);
        }
    }
    lastMouseCanvasPos_ = input.mouseCanvasPos;

    if (input.mouseLeftClicked && input.mouseCanvasPos.has_value()) {
        const Vec2 pos = *input.mouseCanvasPos;
        for (int i = 0; i < kRowCount; ++i) {
            const Row row = static_cast<Row>(i);
            if (rowDimmed(row)) continue;
            if (contains(leftArrowRect(i), pos)) {
                selected_ = row;
                activate(row, -1);
            } else if (contains(rightArrowRect(i), pos)) {
                selected_ = row;
                activate(row, 1);
            } else if (contains(rowRect(i), pos)) {
                selected_ = row;
                activate(row, 1);
            }
        }
    }
}

void SettingsScreen::step(const DriveInput&, double) {}

void SettingsScreen::draw(double) const {
    ClearBackground(render::toRaylib(render::kBlack));
    const int titleWidth = MeasureText("SETTINGS", 20);
    DrawText("SETTINGS", (kCanvasWidth - titleWidth) / 2, kTitleY, 20, render::toRaylib(render::kWhite));

    for (int i = 0; i < kRowCount; ++i) {
        const Row row = static_cast<Row>(i);
        const bool isSelected = row == selected_;
        const bool dimmed = rowDimmed(row);
        const Color textColor = render::toRaylib(dimmed ? render::kTrim : render::kWhite);
        const Rect rect = rowRect(i);

        if (isSelected) {
            DrawRectangle(rect.x, rect.y, rect.w, rect.h, render::toRaylib(render::kFieldSurround));
        }
        DrawText(rowLabel(row).c_str(), kLabelX, rect.y + (kRowHeight - kRowFont) / 2, kRowFont, textColor);

        std::string value;
        bool showArrows = false;
        switch (row) {
            case Row::DisplayMode:
                value = modeLabel(pending_.mode);
                showArrows = true;
                break;
            case Row::Resolution: {
                char buf[32];
                const bool native = dimmed;
                std::snprintf(buf, sizeof buf, "%dx%d%s", native ? display_.desktopWidth() : pending_.width,
                              native ? display_.desktopHeight() : pending_.height, native ? " (NATIVE)" : "");
                value = buf;
                showArrows = !dimmed;
                break;
            }
            case Row::RefreshRate: {
                char buf[32];
                if (dimmed) {
                    std::snprintf(buf, sizeof buf, "%d HZ (DISPLAY)", display_.desktopRefreshRate());
                } else if (pending_.refreshRate == kDisplayDefaultRefreshRate) {
                    std::snprintf(buf, sizeof buf, "DISPLAY DEFAULT");
                } else {
                    std::snprintf(buf, sizeof buf, "%d HZ", pending_.refreshRate);
                }
                value = buf;
                showArrows = !dimmed;
                break;
            }
            case Row::FpsLimit: {
                char buf[32];
                if (pending_.fpsLimit == kUnlimitedFps) std::snprintf(buf, sizeof buf, "UNLIMITED");
                else std::snprintf(buf, sizeof buf, "%d", pending_.fpsLimit);
                value = buf;
                showArrows = true;
                break;
            }
            case Row::Scaling:
                value = pending_.scaling == ScalingMode::Integer ? "PIXEL PERFECT" : "FILL";
                showArrows = true;
                break;
            case Row::Vsync:
                value = pending_.vsync ? "ON" : "OFF";
                showArrows = true;
                break;
            case Row::ShowFps:
                value = pending_.showFps ? "ON" : "OFF";
                showArrows = true;
                break;
            case Row::Apply:
            case Row::ResetDefaults:
            case Row::Back:
                break;
        }

        if (!value.empty()) {
            const int width = MeasureText(value.c_str(), kRowFont);
            DrawText(value.c_str(), kValueCenterX - width / 2, rect.y + (kRowHeight - kRowFont) / 2, kRowFont, textColor);
        }
        if (showArrows) {
            DrawText("<", leftArrowRect(i).x + 5, rect.y + (kRowHeight - kRowFont) / 2, kRowFont, textColor);
            DrawText(">", rightArrowRect(i).x + 5, rect.y + (kRowHeight - kRowFont) / 2, kRowFont, textColor);
        }
        if (isSelected) {
            DrawRectangleLines(rect.x + 4, rect.y + 2, rect.w - 8, rect.h - 4, render::toRaylib(render::kWhite));
        }
    }

    const std::string description = message_.value_or(rowDescription(selected_));
    const int descWidth = MeasureText(description.c_str(), 10);
    DrawText(description.c_str(), (kCanvasWidth - descWidth) / 2, kDescriptionY, 10, render::toRaylib(render::kTrim));

    if (confirming_) {
        const int seconds = std::max(0, static_cast<int>(std::ceil(confirmDeadlineSeconds_ - GetTime())));
        const int panelW = 360;
        const int panelH = 90;
        const int panelX = (kCanvasWidth - panelW) / 2;
        const int panelY = (kCanvasHeight - panelH) / 2;
        DrawRectangle(panelX, panelY, panelW, panelH, render::toRaylib(render::kFieldSurround));
        DrawRectangleLines(panelX, panelY, panelW, panelH, render::toRaylib(render::kWhite));
        const char* title = "KEEP THESE SETTINGS?";
        const int titleW = MeasureText(title, 20);
        DrawText(title, (kCanvasWidth - titleW) / 2, panelY + 14, 20, render::toRaylib(render::kWhite));
        char line[64];
        std::snprintf(line, sizeof line, "ENTER KEEP    ESC REVERT    (%d)", seconds);
        const int lineW = MeasureText(line, 10);
        DrawText(line, (kCanvasWidth - lineW) / 2, panelY + 60, 10, render::toRaylib(render::kWhite));
    }
}

ScreenRequest SettingsScreen::consumeRequest() {
    const ScreenRequest request = pendingRequest_;
    pendingRequest_ = ScreenRequest::None;
    return request;
}

}  // namespace gridlock
