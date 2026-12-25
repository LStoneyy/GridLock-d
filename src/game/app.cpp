#include "game/app.hpp"

#include <raylib.h>
#include <rlgl.h>

#include "game/input.hpp"

namespace gridlock {

namespace {
constexpr double kFixedDt = 1.0 / 120.0;
constexpr double kMaxFrameTime = 0.25;
}  // namespace

App::WindowGuard::WindowGuard(int width, int height) {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(width, height, "GridLock'd");
    // Upper bound for drivers that ignore the vsync hint.
    SetTargetFPS(240);
    SetWindowMinSize(kCanvasWidth, kCanvasHeight);
    // Esc quits in this phase (see FrameInput); once screens exist, it means "back" instead.
    SetExitKey(KEY_NULL);
}

App::WindowGuard::~WindowGuard() {
    CloseWindow();
}

App::App(Options options)
    : options_(std::move(options)), window_(options_.windowWidth, options_.windowHeight) {
}

App::~App() = default;

void App::update(double /*dt*/) {
}

void App::draw(double /*alpha*/) {
    canvas_.drawTestPattern();
}

int App::run() {
    double accumulator = 0.0;

    while (!quit_ && !WindowShouldClose()) {
        // Edge-triggered actions are decided once per rendered frame, regardless of how
        // many (zero, one, or more) fixed steps run below, per specs/01-fundament.md.
        const FrameInput input = pollFrameInput();
        if (input.quitRequested) {
            quit_ = true;
        }
        if (input.toggleFullscreenRequested) {
            // Borderless instead of exclusive: keeps the monitor's native mode, so the integer
            // scaling stays sharp.
            ToggleBorderlessWindowed();
        }

        double frameTime = GetFrameTime();
        if (frameTime > kMaxFrameTime) {
            frameTime = kMaxFrameTime;
        }
        accumulator += frameTime;
        while (accumulator >= kFixedDt) {
            update(kFixedDt);
            accumulator -= kFixedDt;
        }
        const double alpha = accumulator / kFixedDt;

        BeginDrawing();
        draw(alpha);
        canvas_.present(GetRenderWidth(), GetRenderHeight());
        ++renderedFrames_;

        if (options_.screenshotPath.has_value() && renderedFrames_ >= options_.screenshotFrames) {
            // Flush the batch so the screenshot contains this just-drawn frame, taken
            // before EndDrawing()'s buffer swap (LoadImageFromScreen reads the back buffer
            // raylib just drew into, not whatever was last presented).
            rlDrawRenderBatchActive();
            Image image = LoadImageFromScreen();
            const bool saved = ExportImage(image, options_.screenshotPath->c_str());
            UnloadImage(image);
            EndDrawing();
            return saved ? 0 : 1;
        }

        EndDrawing();
    }

    return 0;
}

}  // namespace gridlock
