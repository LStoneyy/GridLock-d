#include "game/app.hpp"

#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <sstream>
#include <string>

#include <raylib.h>
#include <rlgl.h>

#include "core/level_repo.hpp"
#include "game/input.hpp"
#include "game/paths.hpp"

namespace gridlock {

namespace {
constexpr double kFixedDt = 1.0 / 120.0;
constexpr double kMaxFrameTime = 0.25;
constexpr double kPlayfieldOffsetY = 14.0;
constexpr double kPlayfieldHeight = kCanvasHeight - kPlayfieldOffsetY;
constexpr double kPi = 3.14159265358979323846;

// Placeholder palette for parked cars, indexed by ParkedCar::color (0-5).
constexpr std::array<Color, 6> kCarColors = {MAROON, ORANGE, GOLD, LIME, VIOLET, PINK};

Obb translated(const Obb& box, const Vec2& offset) {
    Obb result = box;
    result.center = box.center + offset;
    return result;
}

// Draws one oriented box as a plain rotated rectangle placeholder, in canvas pixel
// coordinates (callers translate playfield-local coordinates into place first, see
// translated() above).
void drawObb(const Obb& box, Color color) {
    const Rectangle rec{
        static_cast<float>(box.center.x),
        static_cast<float>(box.center.y),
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

// Greedy word-wrap (falling back to a character-by-character split for a single word wider
// than maxWidth) so a long message/path fits within maxWidth px at fontSize.
std::vector<std::string> wrapText(const std::string& text, int maxWidth, int fontSize) {
    std::vector<std::string> lines;
    std::string current;
    std::istringstream words(text);
    std::string word;
    while (words >> word) {
        const std::string candidate = current.empty() ? word : current + " " + word;
        if (MeasureText(candidate.c_str(), fontSize) <= maxWidth) {
            current = candidate;
            continue;
        }
        if (!current.empty()) {
            lines.push_back(current);
            current.clear();
        }
        if (MeasureText(word.c_str(), fontSize) <= maxWidth) {
            current = word;
            continue;
        }
        std::string piece;
        for (char c : word) {
            const std::string next = piece + c;
            if (MeasureText(next.c_str(), fontSize) > maxWidth && !piece.empty()) {
                lines.push_back(piece);
                piece = std::string(1, c);
            } else {
                piece = next;
            }
        }
        current = piece;
    }
    if (!current.empty()) lines.push_back(current);
    return lines;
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

App::App(Options options) : options_(std::move(options)), window_(options_.windowWidth, options_.windowHeight) {
    const std::filesystem::path levelsDir = resolveDataDir() / "levels";
    LevelRepo repo = loadLevels(levelsDir);
    for (const std::string& error : repo.errors) {
        std::fprintf(stderr, "%s\n", error.c_str());
    }

    if (!repo.levels.empty()) {
        level_ = repo.levels.front();
        simulation_.emplace(makeSimulation(*level_));
        prevPose_ = simulation_->state().pose;
        currPose_ = simulation_->state().pose;
    } else {
        noLevelMessage_ = "No valid level found. Checked: " + levelsDir.string();
    }
}

App::~App() = default;

void App::resetSimulation() {
    if (!simulation_.has_value()) return;
    simulation_->reset();
    hitCount_ = 0;
    // No interpolation from the pose before the reset.
    prevPose_ = simulation_->state().pose;
    currPose_ = simulation_->state().pose;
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
    if (!simulation_.has_value()) return;
    const std::vector<CollisionEvent> events = simulation_->step(input, dt);
    hitCount_ += static_cast<int>(events.size());
}

void App::draw(double alpha) {
    canvas_.begin();
    ClearBackground(BLACK);

    if (!simulation_.has_value()) {
        const std::vector<std::string> lines = wrapText(noLevelMessage_, kCanvasWidth - 20, 10);
        int y = 70;
        for (const std::string& line : lines) {
            DrawText(line.c_str(), 10, y, 10, RAYWHITE);
            y += 12;
        }
        canvas_.end();
        return;
    }

    // Smaller-than-playfield levels are centered; the area outside the level's own size stays
    // the canvas background (dark), set above.
    const Vec2 fieldOffset{
        (kCanvasWidth - level_->size.x) / 2.0,
        kPlayfieldOffsetY + (kPlayfieldHeight - level_->size.y) / 2.0,
    };

    DrawRectangle(static_cast<int>(fieldOffset.x), static_cast<int>(fieldOffset.y),
                  static_cast<int>(level_->size.x), static_cast<int>(level_->size.y), DARKGRAY);

    // Exit zone: a green placeholder, drawn below the cars and walls.
    drawObb(translated(level_->exit, fieldOffset), Color{0, 180, 0, 160});

    for (const Obb& wall : level_->walls) {
        drawObb(translated(wall, fieldOffset), LIGHTGRAY);
    }
    for (const ParkedCar& car : level_->cars) {
        const VehicleDimensions dims = dimensionsOf(car.type);
        const Obb box{car.pose.pos, Vec2{dims.length / 2.0, dims.width / 2.0}, car.pose.angle};
        const Color color = kCarColors[static_cast<std::size_t>(car.color) % kCarColors.size()];
        drawObb(translated(box, fieldOffset), color);
    }

    const Vec2 pos{
        prevPose_.pos.x + (currPose_.pos.x - prevPose_.pos.x) * alpha,
        prevPose_.pos.y + (currPose_.pos.y - prevPose_.pos.y) * alpha,
    };
    const double angle = lerpAngle(prevPose_.angle, currPose_.angle, alpha);
    const VehicleParams& playerParams = simulation_->params();
    const Obb playerBox{pos, Vec2{playerParams.length / 2.0, playerParams.width / 2.0}, angle};
    drawObb(translated(playerBox, fieldOffset), SKYBLUE);
    drawFrontStripe(translated(playerBox, fieldOffset), RAYWHITE);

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
            currPose_ = simulation_.has_value() ? simulation_->state().pose : currPose_;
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
                currPose_ = simulation_.has_value() ? simulation_->state().pose : currPose_;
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
