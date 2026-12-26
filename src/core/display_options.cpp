#include "core/display_options.hpp"

#include <algorithm>

namespace gridlock {

std::vector<std::pair<int, int>> windowSizeOptions(int desktopWidth, int desktopHeight) {
    static constexpr std::pair<int, int> kAll[] = {
        {640, 360}, {960, 540}, {1280, 720}, {1600, 900}, {1920, 1080}, {2560, 1440}, {3840, 2160},
    };
    std::vector<std::pair<int, int>> result;
    for (const auto& wh : kAll) {
        if (wh.first <= desktopWidth && wh.second <= desktopHeight) result.push_back(wh);
    }
    if (result.empty()) result.push_back({640, 360});
    return result;
}

std::vector<std::pair<int, int>> fullscreenResolutionOptions(const std::vector<VideoMode>& modes) {
    std::vector<std::pair<int, int>> result;
    for (const auto& mode : modes) {
        if (mode.width < 640 || mode.height < 360) continue;
        const auto wh = std::make_pair(mode.width, mode.height);
        if (std::find(result.begin(), result.end(), wh) == result.end()) result.push_back(wh);
    }
    std::sort(result.begin(), result.end());
    return result;
}

std::vector<int> refreshRateOptions(const std::vector<VideoMode>& modes, int width, int height) {
    std::vector<int> rates;
    for (const auto& mode : modes) {
        if (mode.width != width || mode.height != height) continue;
        if (std::find(rates.begin(), rates.end(), mode.refreshRate) == rates.end()) rates.push_back(mode.refreshRate);
    }
    std::sort(rates.begin(), rates.end());
    rates.insert(rates.begin(), kDisplayDefaultRefreshRate);
    return rates;
}

std::vector<int> fpsLimitOptions(int currentDisplayRefreshRate) {
    std::vector<int> options = {30, 60, 120, 144, 165, 240};
    if (currentDisplayRefreshRate > 0 &&
        std::find(options.begin(), options.end(), currentDisplayRefreshRate) == options.end()) {
        options.push_back(currentDisplayRefreshRate);
        std::sort(options.begin(), options.end());
    }
    options.push_back(kUnlimitedFps);
    return options;
}

}  // namespace gridlock
