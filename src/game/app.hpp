#pragma once

#include <optional>
#include <string>

#include "game/canvas.hpp"

namespace gridlock {

// Owns the window, the canvas, and the fixed-step accumulator loop. Later phases add
// screens (play, result, menu) on top of this; update(dt) and draw(alpha) are the seams
// they hook into.
class App {
public:
    struct Options {
        int windowWidth = 960;
        int windowHeight = 540;
        // Dev option: write the framebuffer to this file as PNG after screenshotFrames
        // rendered frames, then exit. See src/game/main.cpp for the command line flags.
        std::optional<std::string> screenshotPath;
        int screenshotFrames = 10;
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
    // order, and Canvas's constructor needs a live GL context (LoadRenderTexture).
    struct WindowGuard {
        WindowGuard(int width, int height);
        ~WindowGuard();
        WindowGuard(const WindowGuard&) = delete;
        WindowGuard& operator=(const WindowGuard&) = delete;
    };

    // Advances the simulation by one fixed step. No-op for now; phase 2 adds the vehicle.
    void update(double dt);
    // Draws one rendered frame. alpha in [0, 1) is how far into the next fixed step the
    // current real time is, for interpolating between the previous and current state.
    void draw(double alpha);

    Options options_;
    WindowGuard window_;
    Canvas canvas_;
    bool quit_ = false;
    int renderedFrames_ = 0;
};

}  // namespace gridlock
