#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "core/level.hpp"
#include "core/math.hpp"
#include "core/simulation.hpp"
#include "game/canvas.hpp"

namespace gridlock {

// Owns the window, the canvas, the loaded levels, the current level's Simulation, and the
// fixed-step accumulator loop. update(dt) and draw(alpha) are the seams later phases (HUD,
// screens) hook into.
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
        // constructed). While set, every rendered frame advances the simulation by exactly 2
        // steps using this script's input instead of real time and live keys; once the
        // script is exhausted, input is DriveInput{} (nothing held) for the rest of the run.
        std::optional<std::vector<DriveScriptStep>> driveScript;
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

    // Advances the simulation by one fixed step, with the given input. A no-op while no level
    // could be loaded (simulation_ is then empty, see the App constructor).
    void update(const DriveInput& input, double dt);
    // Draws one rendered frame. alpha in [0, 1] is how far into the next fixed step the
    // current real time is, for interpolating between the previous and current state (1
    // means "exactly at the current state", used in --drive mode, which has no real time to
    // interpolate against). While no level could be loaded, draws noLevelMessage_ instead of
    // the scene.
    void draw(double alpha);

    // Resets the simulation to the level's start pose and clears interpolation/hit state, so
    // the next draw shows the reset pose with no blending from the pose before it. A no-op
    // while no level could be loaded.
    void resetSimulation();

    // Returns the next scripted input from options_.driveScript, advancing through its
    // segments (see Options::driveScript); DriveInput{} once the script is exhausted.
    DriveInput nextScriptInput();

    Options options_;
    WindowGuard window_;
    Canvas canvas_;
    bool quit_ = false;
    int renderedFrames_ = 0;

    // Set from the first valid level found by loadLevels() at construction (see App::App);
    // left empty (with noLevelMessage_ set instead) if none was valid.
    std::optional<Level> level_;
    std::optional<Simulation> simulation_;
    std::string noLevelMessage_;

    Pose prevPose_;
    Pose currPose_;
    int hitCount_ = 0;

    std::size_t scriptSegmentIndex_ = 0;
    int scriptStepsRemaining_ = 0;
};

}  // namespace gridlock
