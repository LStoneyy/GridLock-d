#include "game/app.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <sstream>
#include <stdexcept>
#include <string>

#include <raylib.h>
#include <rlgl.h>

#include "core/level_repo.hpp"
#include "core/scoring.hpp"
#include "game/input.hpp"
#include "game/paths.hpp"
#include "game/render/hud.hpp"
#include "game/render/palette.hpp"
#include "game/render/palette_raylib.hpp"

namespace gridlock {

namespace {
constexpr double kFixedDt = 1.0 / kStepsPerSecond;
constexpr double kMaxFrameTime = 0.25;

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
    if (!IsWindowReady()) {
        throw std::runtime_error("could not open a window (is a display available?)");
    }
    // Upper bound for drivers that ignore the vsync hint.
    SetTargetFPS(240);
    SetWindowMinSize(kCanvasWidth, kCanvasHeight);
    // Esc quits in this phase (see FrameInput); once a menu screen exists, it means "back".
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
        levels_ = std::move(repo.levels);
        bestScore_.assign(levels_.size(), 0);
        const std::size_t startIndex = std::min(options_.startLevelIndex, levels_.size() - 1);
        startLevel(startIndex);
    } else {
        noLevelMessage_ = "No valid level found. Checked: " + levelsDir.string();
    }
}

App::~App() = default;

void App::startLevel(std::size_t index) {
    currentLevelIndex_ = index;
    play_.emplace(levels_[index], static_cast<int>(index) + 1, static_cast<int>(levels_.size()));
    result_.reset();
    active_ = &*play_;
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

void App::handleRequest(ScreenRequest request) {
    switch (request) {
        case ScreenRequest::None:
            break;
        case ScreenRequest::Quit:
            quit_ = true;
            break;
        case ScreenRequest::ShowResult: {
            const Session& session = play_->session();
            bestScore_[currentLevelIndex_] = std::max(bestScore_[currentLevelIndex_], session.score());
            long long totalScore = 0;
            for (int s : bestScore_) totalScore += s;

            const VehicleDimensions dims = dimensionsOf(VehicleType::Sedan);
            const Obb carBox{session.vehicle().pose.pos, Vec2{dims.length / 2.0, dims.width / 2.0},
                              session.vehicle().pose.angle};

            ResultSummary summary;
            summary.level = session.level();
            summary.carBox = carBox;
            summary.levelNumber = play_->levelNumber();
            summary.totalLevels = play_->totalLevels();
            summary.score = session.score();
            summary.stars = session.stars();
            summary.hits = session.hits();
            summary.timeSeconds = session.timeSeconds();
            summary.parTime = summary.level.parTime;
            summary.totalScore = totalScore;
            summary.isLastLevel = currentLevelIndex_ + 1 == levels_.size();

            result_.emplace(std::move(summary));
            active_ = &*result_;
            break;
        }
        case ScreenRequest::NextLevel:
            startLevel(currentLevelIndex_ + 1);
            break;
        case ScreenRequest::RetryLevel:
            startLevel(currentLevelIndex_);
            break;
        case ScreenRequest::RestartRun:
            std::fill(bestScore_.begin(), bestScore_.end(), 0);
            startLevel(0);
            break;
    }
}

void App::draw(double alpha) {
    canvas_.begin();
    ClearBackground(render::toRaylib(render::kBlack));

    if (options_.hudTest) {
        render::hud::HudState hud;
        hud.levelNumber = 100;
        hud.score = 1000;
        hud.hits = 99;
        hud.timeSeconds = 9 * 60 + 59;
        hud.parTime = 9 * 60 + 59;
        hud.hitFlashSeconds = 0.0;
        render::hud::draw(hud);
        canvas_.end();
        return;
    }

    if (active_ == nullptr) {
        const std::vector<std::string> lines = wrapText(noLevelMessage_, kCanvasWidth - 20, 10);
        int y = 70;
        for (const std::string& line : lines) {
            DrawText(line.c_str(), 10, y, 10, render::toRaylib(render::kWhite));
            y += 12;
        }
        canvas_.end();
        return;
    }

    active_->draw(alpha);
    canvas_.end();
}

int App::run() {
    double accumulator = 0.0;

    while (!quit_ && !WindowShouldClose()) {
        // Edge-triggered actions are decided once per rendered frame, regardless of how
        // many (zero, one, or more) fixed steps run below, per specs/01-fundament.md.
        const FrameInput frameInput = pollFrameInput();
        if (frameInput.toggleFullscreenRequested) {
            // Borderless instead of exclusive: keeps the monitor's native mode, so the
            // integer scaling stays sharp.
            ToggleBorderlessWindowed();
        }

        double alpha = 1.0;
        if (active_ != nullptr) {
            active_->handleInput(frameInput);

            if (options_.driveScript.has_value()) {
                // Dev mode: ignore real time and live keys entirely, exactly 2 fixed steps
                // per rendered frame, scripted input. No sub-step time to interpolate
                // against, so render exactly at the resulting state (alpha = 1). Focus-loss
                // pause (below) must never apply here, or automated screenshots would break.
                active_->step(nextScriptInput(), kFixedDt);
                active_->step(nextScriptInput(), kFixedDt);
                alpha = 1.0;
            } else {
                // Focus lost: driving input counts as released and the simulation pauses
                // (time does not run); the accumulator must not accumulate during the pause.
                if (IsWindowFocused()) {
                    double frameTime = GetFrameTime();
                    if (frameTime > kMaxFrameTime) {
                        frameTime = kMaxFrameTime;
                    }
                    accumulator += frameTime;
                    const DriveInput driveInput = pollDriveInput();
                    while (accumulator >= kFixedDt) {
                        active_->step(driveInput, kFixedDt);
                        accumulator -= kFixedDt;
                    }
                }
                alpha = accumulator / kFixedDt;
            }

            handleRequest(active_->consumeRequest());
        } else if (frameInput.quitRequested) {
            quit_ = true;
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
