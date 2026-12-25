#include "game/app.hpp"

#include <cmath>

#include <raylib.h>
#include <rlgl.h>

#include "game/input.hpp"

namespace gridlock {

namespace {
constexpr double kFixedDt = 1.0 / 120.0;
constexpr double kMaxFrameTime = 0.25;
constexpr double kPlayfieldOffsetY = 14.0;
constexpr double kPi = 3.14159265358979323846;

// Draws one oriented box as a plain rotated rectangle placeholder, in playfield-local
// coordinates (shifted down by kPlayfieldOffsetY to land in the playfield area of the
// canvas; the HUD strip above it stays clear of game objects).
void drawObb(const Obb& box, Color color) {
    const Rectangle rec{
        static_cast<float>(box.center.x),
        static_cast<float>(box.center.y + kPlayfieldOffsetY),
        static_cast<float>(box.half.x * 2.0),
        static_cast<float>(box.half.y * 2.0),
    };
    const Vector2 origin{static_cast<float>(box.half.x), static_cast<float>(box.half.y)};
    const float rotationDeg = static_cast<float>(box.angle * 180.0 / kPi);
    DrawRectanglePro(rec, origin, rotationDeg, color);
}

// Draws a front ("windscreen") stripe across the front third of box, in box's own color plus
// a lighter tint, so the car's heading reads clearly even for a plain placeholder rectangle.
void drawFrontStripe(const Obb& box, Color color) {
    const Vec2 heading = Vec2{1.0, 0.0}.rotated(box.angle);
    Obb stripe = box;
    stripe.half.x = box.half.x / 3.0;
    stripe.center = box.center + heading * (box.half.x - stripe.half.x);
    drawObb(stripe, color);
}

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
    : options_(std::move(options)),
      window_(options_.windowWidth, options_.windowHeight),
      scene_(buildTestScene()),
      simulation_(scene_.playerParams, scene_.obstacles, scene_.playerStart) {
    prevPose_ = simulation_.state().pose;
    currPose_ = simulation_.state().pose;
}

App::~App() = default;

void App::resetSimulation() {
    simulation_.reset();
    hitCount_ = 0;
    // No interpolation from the pose before the reset.
    prevPose_ = simulation_.state().pose;
    currPose_ = simulation_.state().pose;
}

DriveInput App::nextScriptInput() {
    const auto& script = *options_.driveScript;
    if (scriptSegmentIndex_ >= script.size()) {
        return DriveInput{};
    }
    if (scriptStepsRemaining_ == 0) {
        scriptStepsRemaining_ = script[scriptSegmentIndex_].steps;
    }
    const DriveInput input = script[scriptSegmentIndex_].input;
    --scriptStepsRemaining_;
    if (scriptStepsRemaining_ == 0) {
        ++scriptSegmentIndex_;
    }
    return input;
}

void App::update(const DriveInput& input, double dt) {
    const std::vector<CollisionEvent> events = simulation_.step(input, dt);
    hitCount_ += static_cast<int>(events.size());
}

void App::draw(double alpha) {
    canvas_.begin();
    ClearBackground(BLACK);

    // Playfield background (asphalt), offset below the HUD strip, which stays dark/empty.
    DrawRectangle(0, static_cast<int>(kPlayfieldOffsetY), static_cast<int>(scene_.fieldWidth),
                  static_cast<int>(scene_.fieldHeight), DARKGRAY);

    for (const Obstacle& obstacle : scene_.obstacles) {
        // The boundary walls sit outside the field by construction and are never drawn.
        if (obstacle.id == scene_.boundaryObstacleId) {
            continue;
        }
        drawObb(obstacle.box, GRAY);
    }

    const Vec2 pos{
        prevPose_.pos.x + (currPose_.pos.x - prevPose_.pos.x) * alpha,
        prevPose_.pos.y + (currPose_.pos.y - prevPose_.pos.y) * alpha,
    };
    const double angle = lerpAngle(prevPose_.angle, currPose_.angle, alpha);
    const Obb playerBox{pos, Vec2{scene_.playerParams.length / 2.0, scene_.playerParams.width / 2.0}, angle};
    drawObb(playerBox, SKYBLUE);
    drawFrontStripe(playerBox, RAYWHITE);

    DrawText(TextFormat("Hits: %d", hitCount_), 4, 2, 10, WHITE);

    canvas_.end();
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
        if (input.resetRequested) {
            resetSimulation();
        }

        double alpha;
        if (options_.driveScript.has_value()) {
            // Dev mode: ignore real time and live keys entirely, exactly 2 fixed steps per
            // rendered frame, scripted input. No sub-step time to interpolate against, so
            // render exactly at the resulting state (alpha = 1).
            prevPose_ = currPose_;
            update(nextScriptInput(), kFixedDt);
            update(nextScriptInput(), kFixedDt);
            currPose_ = simulation_.state().pose;
            prevPose_ = currPose_;
            alpha = 1.0;
        } else {
            double frameTime = GetFrameTime();
            if (frameTime > kMaxFrameTime) {
                frameTime = kMaxFrameTime;
            }
            accumulator += frameTime;
            const DriveInput driveInput = pollDriveInput();
            while (accumulator >= kFixedDt) {
                prevPose_ = currPose_;
                update(driveInput, kFixedDt);
                currPose_ = simulation_.state().pose;
                accumulator -= kFixedDt;
            }
            alpha = accumulator / kFixedDt;
        }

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
