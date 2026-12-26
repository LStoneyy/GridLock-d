#pragma once

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

// Raylib/GLFW-free: the pure "which values does this settings row offer, and what does
// left/right move to" logic behind src/game/screens/settings_screen.* and src/game/display.*,
// so it stays testable headlessly (see tests/test_display_options.cpp).

namespace gridlock {

// One full-screen video mode a monitor can offer (see game/display.hpp, which gets these from
// GLFW's glfwGetVideoModes).
struct VideoMode {
    int width = 0;
    int height = 0;
    int refreshRate = 0;  // Hz

    friend bool operator==(const VideoMode&, const VideoMode&) = default;
};

// Sentinel shown as "DISPLAY DEFAULT" in the REFRESH RATE row.
inline constexpr int kDisplayDefaultRefreshRate = 0;
// Sentinel shown as "UNLIMITED" in the FPS LIMIT row.
inline constexpr int kUnlimitedFps = 0;

// Window sizes the DISPLAY MODE=Window RESOLUTION row offers: a fixed list of common sizes
// that are not larger than the desktop (always at least one entry: 640x360, the game's own
// minimum window size, is offered even if every other fixed size would be too big).
std::vector<std::pair<int, int>> windowSizeOptions(int desktopWidth, int desktopHeight);

// Distinct resolutions a Fullscreen RESOLUTION row offers: every resolution modes reports, at
// least 640x360, sorted ascending (width then height), without duplicates.
std::vector<std::pair<int, int>> fullscreenResolutionOptions(const std::vector<VideoMode>& modes);

// Refresh rates available for one resolution (sorted ascending), with kDisplayDefaultRefreshRate
// first.
std::vector<int> refreshRateOptions(const std::vector<VideoMode>& modes, int width, int height);

// 30/60/120/144/165/240, plus currentDisplayRefreshRate too if it isn't already one of those
// (inserted in sorted order), then kUnlimitedFps last.
std::vector<int> fpsLimitOptions(int currentDisplayRefreshRate);

// Steps through a duplicate-free list of ascending options (a sentinel may come last): current is treated as if inserted at
// its sorted position even when it isn't actually present in options (e.g. a value loaded from
// settings.json that this monitor no longer offers), so stepping from it still moves to a
// sensible neighbour. direction is +1 (right/forward) or -1 (left/back). Clamped at both ends
// (stepping past the last/first option stays there).
template <typename T>
T stepOption(const std::vector<T>& options, T current, int direction) {
    if (options.empty()) return current;
    // Looked up by value first: fpsLimitOptions ends with 0 (unlimited), so it is not sorted
    // throughout and a binary search would not find that entry.
    auto it = std::find(options.begin(), options.end(), current);
    const bool present = it != options.end();
    if (!present) it = std::find_if(options.begin(), options.end(), [&](const T& option) { return !(option < current); });
    const long long idx = static_cast<long long>(it - options.begin());
    long long target = present ? idx + direction : (direction > 0 ? idx : idx - 1);
    if (target < 0) target = 0;
    const long long last = static_cast<long long>(options.size()) - 1;
    if (target > last) target = last;
    return options[static_cast<std::size_t>(target)];
}

}  // namespace gridlock
