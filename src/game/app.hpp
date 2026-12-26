#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "core/level.hpp"
#include "core/progress.hpp"
#include "core/settings.hpp"
#include "core/simulation.hpp"
#include "game/canvas.hpp"
#include "game/display.hpp"
#include "game/screens/menu.hpp"
#include "game/screens/play.hpp"
#include "game/screens/result.hpp"
#include "game/screens/screen.hpp"
#include "game/screens/settings_screen.hpp"

namespace gridlock {

// Owns the window, the canvas, the loaded levels, progress, settings/display, the active
// Screen (Menu, Play, Result or Settings) and the fixed-step accumulator loop.
class App {
public:
    struct Options {
        int windowWidth = 1280;
        int windowHeight = 720;
        // --window WxH: forces Window mode at this size for this run only (see App::App);
        // the saved settings.json display values are left untouched.
        bool forceWindow = false;
        // Dev option: write the framebuffer to this file as PNG after screenshotFrames
        // rendered frames, then exit. See src/game/main.cpp for the command line flags.
        std::optional<std::string> screenshotPath;
        int screenshotFrames = 10;
        // Dev option (--drive): a pre-parsed, already-validated drive script (see
        // core/simulation.hpp, parseDriveScript, used by main.cpp before this is
        // constructed). While set, every rendered frame advances by exactly 2 fixed steps
        // using this script's input instead of real time and live keys (and the
        // window-focus pause below never applies); once the script is exhausted, input is
        // DriveInput{} (nothing held) for the rest of the run.
        std::optional<std::vector<DriveScriptStep>> driveScript;
        // --level N (1-based position in the loaded level list); already validated by
        // main.cpp before the window opens. Set means "start that level directly, skip the
        // menu"; unset means "start in the Menu" (see App::App).
        std::optional<std::size_t> startLevelIndex;
        // Dev option (--hud-test): render only the HUD, with the extreme values LV 100,
        // SCORE 1000, HITS 99, 09:59/09:59, for a screenshot check (see
        // game/render/hud.hpp); otherwise behaves like a normal run (including
        // --screenshot/--frames).
        bool hudTest = false;
        // Dev option (--settings): start directly on the settings screen, for screenshots.
        bool startInSettings = false;
    };

    explicit App(Options options);
    ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    // Runs the main loop until the window is closed, Esc is pressed (in the Menu; Esc in Play
    // or Result returns to the Menu instead), or (dev option) the requested screenshot has
    // been taken. Returns the process exit code.
    int run();

private:
    // Opens the raylib window on construction and closes it on destruction. A member rather
    // than free calls in App's own ctor/dtor body, so it is guaranteed to exist before
    // canvas_ (declared below it) is constructed: member init order follows declaration
    // order, and Canvas needs a live GL context at construction (LoadRenderTexture).
    struct WindowGuard {
        WindowGuard(int width, int height);
        ~WindowGuard();
        WindowGuard(const WindowGuard&) = delete;
        WindowGuard& operator=(const WindowGuard&) = delete;
    };

    // Draws one rendered frame: the --hud-test placeholder, the "no level" fallback message,
    // or the active screen's draw(alpha), then (if settings say so) the FPS counter.
    void draw(double alpha);

    // Builds a fresh Play screen for levels_[index] and makes it active; drops any other
    // screen that was active (see the "object lifetimes" note in the phase 8 spec).
    void startLevel(std::size_t index);

    // Builds a fresh Menu screen (preselecting initialIndex) and makes it active; drops any
    // other screen that was active.
    void showMenu(std::size_t initialIndex);

    // Builds a fresh SettingsScreen and makes it active; remembers the Menu's own selection
    // (if a Menu was active) so returning from Settings keeps it (see ScreenRequest::ShowMenu
    // handling in handleRequest()).
    void showSettings();

    // The first level with no stored Progress result, or 0 if every loaded level has one (or
    // there are no levels); used to preselect the Menu on a cold start (see App::App).
    std::size_t firstUnfinishedLevel() const;

    // Acts on the active screen's consumeRequest() for this frame: switches screens, quits,
    // or does nothing (ScreenRequest::None).
    void handleRequest(ScreenRequest request);

    // F11 (see FrameInput::toggleFullscreenRequested): toggles between Window and Borderless
    // (from Fullscreen too, landing on Borderless), applies and saves.
    void toggleWindowBorderless();

    // Returns the next scripted input from options_.driveScript, advancing through its
    // segments; DriveInput{} once the script is exhausted.
    DriveInput nextScriptInput();

    Options options_;

    // Loaded once at construction (see core/settings.hpp); std::nullopt when no usable
    // XDG_CONFIG_HOME/HOME was found, in which case settings are never saved (SettingsFile
    // itself stays a safe no-op in that case, see SettingsFile::save).
    SettingsFile settingsFile_;
    std::optional<std::filesystem::path> settingsPath_;

    WindowGuard window_;
    Canvas canvas_;
    Display display_;
    bool quit_ = false;
    int renderedFrames_ = 0;

    // Updated about twice a second (see draw()), not every frame, so the FPS counter text
    // does not flicker.
    double fpsCounterStart_ = 0.0;
    int fpsCounterFrames_ = 0;
    int fpsCounterValue_ = 0;

    // Set from loadLevels() at construction (see App::App); left empty (with
    // noLevelMessage_ set instead, and active_ left null) if no level was valid.
    std::vector<Level> levels_;
    std::size_t currentLevelIndex_ = 0;
    std::string noLevelMessage_;

    // Loaded once at construction (see core/progress.hpp); std::nullopt when no usable
    // XDG_DATA_HOME/HOME was found, in which case the game plays on without saving.
    Progress progress_;
    std::optional<std::filesystem::path> progressPath_;

    std::optional<Menu> menu_;
    std::optional<Play> play_;
    std::optional<Result> result_;
    std::optional<SettingsScreen> settingsScreen_;
    Screen* active_ = nullptr;

    // The Menu's own selection cursor when ShowSettings was requested (see showSettings()),
    // so ScreenRequest::ShowMenu (Settings' Back/Esc) can restore it instead of the level
    // last played.
    std::optional<std::size_t> menuReturnIndex_;

    std::size_t scriptSegmentIndex_ = 0;
    int scriptStepsRemaining_ = 0;
};

}  // namespace gridlock
