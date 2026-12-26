#include "game/app.hpp"

#include <algorithm>
#include <cmath>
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
constexpr double kFpsCounterIntervalSeconds = 0.5;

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
    // Upper bound for drivers that ignore the vsync hint; Display::apply/setFpsLimit (see
    // game/app.cpp's ctor body) applies the real, saved FPS limit right after this.
    SetTargetFPS(240);
    SetWindowMinSize(kCanvasWidth, kCanvasHeight);
    // Esc never closes the window directly; it is each screen's own FrameInput::quitRequested
    // to interpret (Quit in the Menu, ShowMenu from Play/Result, see ScreenRequest).
    SetExitKey(KEY_NULL);
}

App::WindowGuard::~WindowGuard() {
    CloseWindow();
}

App::App(Options options)
    : options_(std::move(options)), window_(options_.windowWidth, options_.windowHeight) {
    settingsPath_ = defaultSettingsPath();
    settingsFile_ = settingsPath_.has_value() ? SettingsFile::load(*settingsPath_) : SettingsFile{};
    for (const std::string& message : settingsFile_.messages()) {
        std::fprintf(stderr, "%s\n", message.c_str());
    }
    if (!settingsPath_.has_value()) {
        std::fprintf(stderr, "settings: no usable XDG_CONFIG_HOME or HOME; running without saving settings\n");
    }

    if (options_.forceWindow) {
        // --window forces plain Window mode at this size for this run only; the window
        // already is that (WindowGuard above), so just apply the saved vsync/FPS limit and
        // leave the saved display mode/resolution/refresh rate on disk untouched.
        display_.refreshMonitorInfo();
        display_.setVsync(settingsFile_.settings().vsync);
        display_.setFpsLimit(settingsFile_.settings().fpsLimit);
    } else if (!display_.apply(settingsFile_.settings())) {
        // Saved Fullscreen settings no longer exist on this display: Display::apply already
        // fell back to Borderless; persist that so next launch doesn't retry and fail again.
        settingsFile_.settings().mode = DisplayMode::Borderless;
        std::string error;
        if (!settingsFile_.save(error)) {
            std::fprintf(stderr, "settings: could not save: %s\n", error.c_str());
        }
        std::fprintf(stderr, "settings: saved Fullscreen mode is no longer available, using Borderless\n");
    }

    const std::filesystem::path levelsDir = resolveDataDir() / "levels";
    LevelRepo repo = loadLevels(levelsDir);
    for (const std::string& error : repo.errors) {
        std::fprintf(stderr, "%s\n", error.c_str());
    }

    if (!repo.levels.empty()) {
        levels_ = std::move(repo.levels);

        progressPath_ = defaultProgressPath();
        if (progressPath_.has_value()) {
            progress_ = Progress::load(*progressPath_);
            for (const std::string& message : progress_.messages()) {
                std::fprintf(stderr, "%s\n", message.c_str());
            }
        } else {
            std::fprintf(stderr, "progress: no usable XDG_DATA_HOME or HOME; playing without saving progress\n");
        }

        if (options_.startLevelIndex.has_value()) {
            const std::size_t startIndex = std::min(*options_.startLevelIndex, levels_.size() - 1);
            startLevel(startIndex);
        } else {
            showMenu(firstUnfinishedLevel());
        }
    } else {
        noLevelMessage_ = "No valid level found. Checked: " + levelsDir.string();
    }

    if (options_.startInSettings) {
        showSettings();
    }
}

App::~App() = default;

std::size_t App::firstUnfinishedLevel() const {
    for (std::size_t i = 0; i < levels_.size(); ++i) {
        if (!progress_.best(levels_[i].id).has_value()) return i;
    }
    return 0;
}

void App::startLevel(std::size_t index) {
    currentLevelIndex_ = index;
    play_.emplace(levels_[index], static_cast<int>(index) + 1, static_cast<int>(levels_.size()));
    menu_.reset();
    result_.reset();
    settingsScreen_.reset();
    active_ = &*play_;
}

void App::showMenu(std::size_t initialIndex) {
    menu_.emplace(levels_, progress_, initialIndex);
    play_.reset();
    result_.reset();
    settingsScreen_.reset();
    active_ = &*menu_;
}

void App::showSettings() {
    menuReturnIndex_ = menu_.has_value() ? std::optional<std::size_t>(menu_->selectedIndex()) : std::nullopt;
    settingsScreen_.emplace(settingsFile_, display_);
    menu_.reset();
    play_.reset();
    result_.reset();
    active_ = &*settingsScreen_;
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

void App::toggleWindowBorderless() {
    if (settingsScreen_.has_value() && settingsScreen_->confirming()) return;
    Settings settings = settingsFile_.settings();
    settings.mode = settings.mode == DisplayMode::Borderless ? DisplayMode::Window : DisplayMode::Borderless;
    settingsFile_.setSettings(settings);
    display_.apply(settingsFile_.settings());
    if (settingsScreen_.has_value()) settingsScreen_->syncWithApplied();
    std::string error;
    if (!settingsFile_.save(error)) {
        std::fprintf(stderr, "settings: could not save: %s\n", error.c_str());
    }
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

            LevelResult runResult;
            runResult.score = session.score();
            runResult.stars = session.stars();
            runResult.hits = session.hits();
            runResult.timeMs = std::llround(session.timeSeconds() * 1000.0);
            progress_.record(session.level().id, runResult);
            if (progressPath_.has_value()) {
                std::string error;
                if (!progress_.save(error)) {
                    std::fprintf(stderr, "progress: could not save %s: %s\n", progressPath_->string().c_str(),
                                 error.c_str());
                }
            }

            long long totalScore = 0;
            for (const Level& level : levels_) {
                if (const auto best = progress_.best(level.id)) totalScore += best->score;
            }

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
            menu_.reset();
            active_ = &*result_;
            break;
        }
        case ScreenRequest::NextLevel:
            startLevel(currentLevelIndex_ + 1);
            break;
        case ScreenRequest::RetryLevel:
            startLevel(currentLevelIndex_);
            break;
        case ScreenRequest::ShowMenu:
            showMenu(menuReturnIndex_.value_or(currentLevelIndex_));
            menuReturnIndex_.reset();
            break;
        case ScreenRequest::StartLevel:
            startLevel(menu_->selectedIndex());
            break;
        case ScreenRequest::ShowSettings:
            showSettings();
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
    } else if (active_ == nullptr) {
        const std::vector<std::string> lines = wrapText(noLevelMessage_, kCanvasWidth - 80, 10);
        int y = 150;
        for (const std::string& line : lines) {
            DrawText(line.c_str(), 40, y, 10, render::toRaylib(render::kWhite));
            y += 14;
        }
    } else {
        active_->draw(alpha);
    }

    if (settingsFile_.settings().showFps) {
        // Counted here: raylib's GetFPS() only works when it is called every frame.
        ++fpsCounterFrames_;
        const double elapsed = GetTime() - fpsCounterStart_;
        if (elapsed >= kFpsCounterIntervalSeconds) {
            // A long gap means the counter was off meanwhile; start over.
            if (elapsed < 4.0 * kFpsCounterIntervalSeconds) {
                fpsCounterValue_ = static_cast<int>(std::lround(fpsCounterFrames_ / elapsed));
            }
            fpsCounterFrames_ = 0;
            fpsCounterStart_ = GetTime();
        }
        char buf[16];
        std::snprintf(buf, sizeof buf, "%d FPS", fpsCounterValue_);
        // Bottom-right corner: clear of the HUD strip (top, Play/Result) and of the
        // centered hint/description lines (Menu/Settings) on every screen.
        const int width = MeasureText(buf, 10);
        DrawRectangle(kCanvasWidth - width - 10, kCanvasHeight - 17, width + 10, 17, render::toRaylib(render::kFieldSurround));
        DrawText(buf, kCanvasWidth - width - 5, kCanvasHeight - 13, 10, render::toRaylib(render::kWhite));
    }

    canvas_.end();
}

int App::run() {
    double accumulator = 0.0;

    while (!quit_ && !WindowShouldClose()) {
        // Edge-triggered actions are decided once per rendered frame, regardless of how
        // many (zero, one, or more) fixed steps run below, per specs/01-fundament.md.
        const FrameInput frameInput = pollFrameInput(settingsFile_.settings().scaling);
        if (frameInput.toggleFullscreenRequested) {
            toggleWindowBorderless();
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
        canvas_.present(GetRenderWidth(), GetRenderHeight(), settingsFile_.settings().scaling);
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
