#pragma once

#include <optional>
#include <string>

#include "core/math.hpp"
#include "core/settings.hpp"
#include "game/display.hpp"
#include "game/screens/screen.hpp"

namespace gridlock {

// The settings screen: DISPLAY MODE, RESOLUTION, REFRESH RATE and an APPLY row (the first
// three are pending until applied), then SCALING, FPS LIMIT, VSYNC and SHOW FPS (immediate), then
// RESET TO DEFAULTS and BACK. See
// specs/09-grafik-einstellungen.md.
class SettingsScreen : public Screen {
public:
    enum class Row {
        DisplayMode,
        Resolution,
        RefreshRate,
        Apply,
        Scaling,
        FpsLimit,
        Vsync,
        ShowFps,
        ResetDefaults,
        Back,
    };
    static constexpr int kRowCount = static_cast<int>(Row::Back) + 1;

    // file/display are owned by App and must outlive this screen; every change (immediate or
    // applied) is written straight into file's own Settings (see core/settings.hpp) and saved
    // from here, so App never needs its own separate copy.
    SettingsScreen(SettingsFile& file, Display& display);

    // True while the "keep these settings?" question is open; F11 is ignored meanwhile.
    bool confirming() const { return confirming_; }
    // Takes over settings that were changed from outside (F11), dropping pending changes.
    void syncWithApplied() { pending_ = file_.settings(); }

    void handleInput(const FrameInput& input) override;
    void step(const DriveInput& input, double dt) override;
    void draw(double alpha) const override;
    ScreenRequest consumeRequest() override;

private:
    bool rowDimmed(Row row) const;
    bool applyPending() const;
    void moveSelection(int direction);
    void activate(Row row, int direction);
    void stepDisplayMode(int direction);
    void stepResolution(int direction);
    void stepRefreshRate(int direction);
    void stepFpsLimit(int direction);
    void doApply();
    void doResetDefaults();
    void confirmFullscreen();
    void revertFullscreen();
    void saveNow();

    SettingsFile& file_;
    Display& display_;
    // Working copy: DisplayMode/Resolution/RefreshRate stay here until Apply (see doApply());
    // every other field is written straight into file_.settings() too, so this always matches
    // it for those (kept here as well purely so draw() has one place to read every value).
    Settings pending_;

    Row selected_ = Row::DisplayMode;
    std::optional<Vec2> lastMouseCanvasPos_;
    ScreenRequest pendingRequest_ = ScreenRequest::None;

    // "KEEP THESE SETTINGS?" overlay after applying Fullscreen; countdown by wall-clock time
    // (see settings_screen.cpp), not the fixed-step simulation clock, so it keeps running
    // even while the window is unfocused.
    bool confirming_ = false;
    double confirmDeadlineSeconds_ = 0.0;
    Settings preConfirmSettings_;

    // A transient message (e.g. "requested mode unavailable, using borderless") shown on the
    // description line instead of the selected row's own description for a few seconds.
    std::optional<std::string> message_;
    double messageDeadlineSeconds_ = 0.0;
};

}  // namespace gridlock
