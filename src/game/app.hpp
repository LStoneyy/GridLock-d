#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "core/level.hpp"
#include "core/simulation.hpp"
#include "game/canvas.hpp"
#include "game/screens/play.hpp"
#include "game/screens/result.hpp"
#include "game/screens/screen.hpp"

namespace gridlock {

// Owns the window, the canvas, the loaded levels, the active Screen (Play or Result) and the
// fixed-step accumulator loop.
class App {
public:
    struct Options {
        int windowWidth = 960;
        int windowHeight = 540;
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
        // main.cpp before the window opens.
        std::size_t startLevelIndex = 0;
        // Dev option (--hud-test): render only the HUD, with the extreme values LV 100,
        // SCORE 1000, HITS 99, 09:59/09:59, for a screenshot check (see
        // game/render/hud.hpp); otherwise behaves like a normal run (including
        // --screenshot/--frames).
        bool hudTest = false;
    };

    explicit App(Options options);
    ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    // Runs the main loop until the window is closed, Esc is pressed, or (dev option) the
    // requested screenshot has been taken. Returns the process exit code.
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
    // or the active screen's draw(alpha).
    void draw(double alpha);

    // Builds a fresh Play screen for levels_[index] and makes it active.
    void startLevel(std::size_t index);

    // Acts on the active screen's consumeRequest() for this frame: switches screens, quits,
    // or does nothing (ScreenRequest::None).
    void handleRequest(ScreenRequest request);

    // Returns the next scripted input from options_.driveScript, advancing through its
    // segments; DriveInput{} once the script is exhausted.
    DriveInput nextScriptInput();

    Options options_;
    WindowGuard window_;
    Canvas canvas_;
    bool quit_ = false;
    int renderedFrames_ = 0;

    // Set from loadLevels() at construction (see App::App); left empty (with
    // noLevelMessage_ set instead, and active_ left null) if no level was valid.
    std::vector<Level> levels_;
    std::size_t currentLevelIndex_ = 0;
    // Best score reached so far this run on each level in levels_, for the final summary
    // panel after the last level (see ResultSummary::totalScore).
    std::vector<int> bestScore_;
    std::string noLevelMessage_;

    std::optional<Play> play_;
    std::optional<Result> result_;
    Screen* active_ = nullptr;

    std::size_t scriptSegmentIndex_ = 0;
    int scriptStepsRemaining_ = 0;
};

}  // namespace gridlock
