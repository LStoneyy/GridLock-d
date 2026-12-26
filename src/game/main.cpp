#include <charconv>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <optional>
#include <string>
#include <string_view>

#include <raylib.h>

#include "core/level_repo.hpp"
#include "core/simulation.hpp"
#include "game/app.hpp"
#include "game/paths.hpp"

namespace {

bool parseDimensions(std::string_view text, int& width, int& height) {
    const auto sep = text.find_first_of("xX");
    if (sep == std::string_view::npos) {
        return false;
    }
    const std::string_view wPart = text.substr(0, sep);
    const std::string_view hPart = text.substr(sep + 1);

    int w = 0;
    int h = 0;
    const auto wResult = std::from_chars(wPart.data(), wPart.data() + wPart.size(), w);
    const auto hResult = std::from_chars(hPart.data(), hPart.data() + hPart.size(), h);
    const bool wOk = wResult.ec == std::errc{} && wResult.ptr == wPart.data() + wPart.size();
    const bool hOk = hResult.ec == std::errc{} && hResult.ptr == hPart.data() + hPart.size();
    if (!wOk || !hOk || w <= 0 || h <= 0) {
        return false;
    }
    width = w;
    height = h;
    return true;
}

bool parsePositiveInt(std::string_view text, int& value) {
    int v = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), v);
    if (result.ec != std::errc{} || result.ptr != text.data() + text.size() || v <= 0) {
        return false;
    }
    value = v;
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    // Set before anything else logs, so no INFO-level startup noise leaks through.
    SetTraceLogLevel(LOG_WARNING);

    gridlock::App::Options options;
    std::optional<int> requestedLevel;  // 1-based, from --level; validated below

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--window") {
            if (i + 1 >= argc || !parseDimensions(argv[++i], options.windowWidth, options.windowHeight)) {
                std::fprintf(stderr, "error: --window expects WIDTHxHEIGHT, e.g. 960x540\n");
                return 2;
            }
            options.forceWindow = true;
        } else if (arg == "--settings") {
            options.startInSettings = true;
        } else if (arg == "--screenshot") {
            if (i + 1 >= argc || argv[i + 1][0] == '\0') {
                std::fprintf(stderr, "error: --screenshot expects a file path\n");
                return 2;
            }
            options.screenshotPath = argv[++i];
        } else if (arg == "--frames") {
            if (i + 1 >= argc || !parsePositiveInt(argv[++i], options.screenshotFrames)) {
                std::fprintf(stderr, "error: --frames expects a positive integer\n");
                return 2;
            }
        } else if (arg == "--drive") {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "error: --drive expects a script, e.g. w:60,wa:120,-:30\n");
                return 2;
            }
            std::string error;
            auto script = gridlock::parseDriveScript(argv[++i], error);
            if (!script.has_value()) {
                std::fprintf(stderr, "error: --drive: %s\n", error.c_str());
                return 2;
            }
            options.driveScript = std::move(script);
        } else if (arg == "--level") {
            int level = 0;
            if (i + 1 >= argc || !parsePositiveInt(argv[++i], level)) {
                std::fprintf(stderr, "error: --level expects a positive integer (1-based position in the level list)\n");
                return 2;
            }
            requestedLevel = level;
        } else if (arg == "--hud-test") {
            options.hudTest = true;
        } else {
            std::fprintf(stderr, "error: unknown option '%.*s'\n", static_cast<int>(arg.size()), arg.data());
            return 2;
        }
    }

    // Checked before the window opens: load the levels now, once, rather than let App's own
    // (separate) load silently clamp an out-of-range index later.
    if (requestedLevel.has_value()) {
        const gridlock::LevelRepo repo = gridlock::loadLevels(gridlock::resolveDataDir() / "levels");
        if (*requestedLevel < 1 || static_cast<std::size_t>(*requestedLevel) > repo.levels.size()) {
            std::fprintf(stderr, "error: --level %d is out of range (%zu level(s) available)\n", *requestedLevel,
                         repo.levels.size());
            return 2;
        }
        options.startLevelIndex = static_cast<std::size_t>(*requestedLevel - 1);
    }

    TraceLog(LOG_INFO, "Data directory: %s", gridlock::resolveDataDir().c_str());

    try {
        gridlock::App app(std::move(options));
        return app.run();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
}
