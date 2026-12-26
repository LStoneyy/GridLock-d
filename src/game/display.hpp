#pragma once

#include <vector>

#include "core/display_options.hpp"
#include "core/settings.hpp"

namespace gridlock {

// Applies Settings to the actual window (see game/app.cpp, which owns the raylib window
// itself via WindowGuard; a Display must only be used while that window is open). Window
// mode uses only raylib's own public API (SetWindowSize/SetWindowPosition); Borderless uses
// raylib's own SetWindowState(FLAG_BORDERLESS_WINDOWED_MODE) (native resolution); Fullscreen
// needs an exact resolution and refresh rate, which raylib's own ToggleFullscreen() cannot
// express (it always uses the monitor's current/native mode), so that one goes through GLFW
// directly (see apply()'s comment). VSync is applied as a raw glfwSwapInterval (so a
// subsequent raylib mode switch, which can silently force vsync back on via its own
// FLAG_VSYNC_HINT bookkeeping, does not undo it); FPS limit through raylib's SetTargetFPS.
class Display {
public:
    // Reads the monitor the window currently sits on: its available video modes (for the
    // settings screen's option lists, see core/display_options.hpp) and its current
    // (desktop) resolution/refresh rate. Called by apply() itself, so normally no need to
    // call this directly; exposed for the settings screen to query between apply() calls.
    void refreshMonitorInfo();

    const std::vector<VideoMode>& videoModes() const { return videoModes_; }
    int desktopWidth() const { return desktopWidth_; }
    int desktopHeight() const { return desktopHeight_; }
    int desktopRefreshRate() const { return desktopRefreshRate_; }

    // Applies settings to the window (mode, resolution, refresh rate, vsync, FPS limit).
    // Returns false when settings.mode is Fullscreen but (settings.width, settings.height,
    // settings.refreshRate) is not actually one of videoModes() (e.g. a stale/foreign value):
    // in that case the window is left in Borderless instead (still applied), and the caller
    // should correct its own copy of Settings (mode = Borderless) and report the fallback.
    bool apply(const Settings& settings);

    // VSync/FPS limit alone, without a full apply() (see settings_screen: these two, plus
    // SHOW FPS, take effect immediately rather than waiting for an APPLY/confirm step).
    void setVsync(bool enabled);
    void setFpsLimit(int fpsLimit);

private:
    bool applyFullscreen(const Settings& settings);
    void applyBorderless();
    void applyWindow(const Settings& settings);
    bool videoModeExists(int width, int height, int refreshRate) const;

    std::vector<VideoMode> videoModes_;
    int desktopWidth_ = 1280;
    int desktopHeight_ = 720;
    int desktopRefreshRate_ = 60;
};

}  // namespace gridlock
