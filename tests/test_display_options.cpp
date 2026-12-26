#include <doctest/doctest.h>

#include "core/display_options.hpp"

using gridlock::fpsLimitOptions;
using gridlock::fullscreenResolutionOptions;
using gridlock::refreshRateOptions;
using gridlock::stepOption;
using gridlock::VideoMode;
using gridlock::windowSizeOptions;

TEST_CASE("windowSizeOptions: only sizes not larger than the desktop, in order") {
    const auto options = windowSizeOptions(1920, 1080);
    const std::vector<std::pair<int, int>> expected = {
        {640, 360}, {960, 540}, {1280, 720}, {1600, 900}, {1920, 1080},
    };
    CHECK(options == expected);
}

TEST_CASE("windowSizeOptions: always at least 640x360, even on a tiny desktop") {
    const auto options = windowSizeOptions(320, 240);
    CHECK(options == std::vector<std::pair<int, int>>{{640, 360}});
}

TEST_CASE("windowSizeOptions: a 4K desktop offers every fixed size") {
    const auto options = windowSizeOptions(3840, 2160);
    CHECK(options.size() == 7);
    CHECK(options.back() == std::pair(3840, 2160));
}

TEST_CASE("fullscreenResolutionOptions: distinct resolutions at least 640x360, sorted, deduplicated") {
    const std::vector<VideoMode> modes = {
        {1920, 1080, 60}, {1920, 1080, 144}, {1280, 720, 60}, {320, 240, 60}, {2560, 1440, 165},
    };
    const auto options = fullscreenResolutionOptions(modes);
    const std::vector<std::pair<int, int>> expected = {{1280, 720}, {1920, 1080}, {2560, 1440}};
    CHECK(options == expected);
}

TEST_CASE("refreshRateOptions: rates for one resolution, sorted, with DISPLAY DEFAULT (0) first") {
    const std::vector<VideoMode> modes = {
        {1920, 1080, 144}, {1920, 1080, 60}, {1920, 1080, 120}, {1280, 720, 60},
    };
    const auto options = refreshRateOptions(modes, 1920, 1080);
    const std::vector<int> expected = {0, 60, 120, 144};
    CHECK(options == expected);
}

TEST_CASE("refreshRateOptions: a resolution with no matching mode still offers DISPLAY DEFAULT") {
    const std::vector<VideoMode> modes = {{1920, 1080, 60}};
    CHECK(refreshRateOptions(modes, 1280, 720) == std::vector<int>{0});
}

TEST_CASE("fpsLimitOptions: the fixed list plus UNLIMITED last") {
    const auto options = fpsLimitOptions(60);  // 60 already in the fixed list
    CHECK(options == std::vector<int>{30, 60, 120, 144, 165, 240, 0});
}

TEST_CASE("fpsLimitOptions: an unusual display refresh rate is inserted in sorted order") {
    const auto options = fpsLimitOptions(75);
    CHECK(options == std::vector<int>{30, 60, 75, 120, 144, 165, 240, 0});
}

TEST_CASE("stepOption: moves to the next/previous present value") {
    const std::vector<int> options = {10, 20, 30, 40};
    CHECK(stepOption(options, 20, 1) == 30);
    CHECK(stepOption(options, 20, -1) == 10);
}

TEST_CASE("stepOption: clamps at both ends") {
    const std::vector<int> options = {10, 20, 30};
    CHECK(stepOption(options, 30, 1) == 30);
    CHECK(stepOption(options, 10, -1) == 10);
}

TEST_CASE("stepOption: a value not in the list is treated as if inserted at its sorted position") {
    const std::vector<int> options = {10, 20, 40, 50};
    // 25 would sort between 20 and 40.
    CHECK(stepOption(options, 25, 1) == 40);
    CHECK(stepOption(options, 25, -1) == 20);
    // Below the first/above the last option entirely.
    CHECK(stepOption(options, 1, 1) == 10);
    CHECK(stepOption(options, 1, -1) == 10);
    CHECK(stepOption(options, 1000, 1) == 50);
    CHECK(stepOption(options, 1000, -1) == 50);
}

TEST_CASE("stepOption: works on pairs (resolutions), not just plain numbers") {
    const std::vector<std::pair<int, int>> options = {{640, 360}, {1280, 720}, {1920, 1080}};
    CHECK(stepOption(options, std::make_pair(1280, 720), 1) == std::make_pair(1920, 1080));
    CHECK(stepOption(options, std::make_pair(1280, 720), -1) == std::make_pair(640, 360));
}

TEST_CASE("stepOption: an empty list returns current unchanged") {
    const std::vector<int> empty;
    CHECK(stepOption(empty, 42, 1) == 42);
}

TEST_CASE("stepOption: UNLIMITED is the last FPS limit and can be left again") {
    const std::vector<int> options = fpsLimitOptions(60);
    using gridlock::kUnlimitedFps;
    CHECK(stepOption(options, 240, 1) == kUnlimitedFps);
    CHECK(stepOption(options, kUnlimitedFps, 1) == kUnlimitedFps);
    CHECK(stepOption(options, kUnlimitedFps, -1) == 240);
    CHECK(stepOption(options, 100, 1) == 120);
    CHECK(stepOption(options, 100, -1) == 60);
}
