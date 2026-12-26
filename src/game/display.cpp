#include "game/display.hpp"

#include <raylib.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

namespace gridlock {

namespace {

// The monitor the window is currently on, the same way raylib's own GetCurrentMonitor()
// resolves it, as a GLFWmonitor* (raylib's own index is not exposed otherwise).
GLFWmonitor* currentMonitor() {
    int count = 0;
    GLFWmonitor** monitors = glfwGetMonitors(&count);
    if (monitors == nullptr || count == 0) return nullptr;
    const int index = GetCurrentMonitor();
    if (index >= 0 && index < count) return monitors[index];
    return glfwGetPrimaryMonitor();
}

}  // namespace

void Display::refreshMonitorInfo() {
    videoModes_.clear();
    GLFWmonitor* monitor = currentMonitor();
    if (monitor == nullptr) return;

    int count = 0;
    const GLFWvidmode* modes = glfwGetVideoModes(monitor, &count);
    for (int i = 0; i < count; ++i) {
        videoModes_.push_back(VideoMode{modes[i].width, modes[i].height, modes[i].refreshRate});
    }

    if (const GLFWvidmode* current = glfwGetVideoMode(monitor); current != nullptr && !IsWindowFullscreen()) {
        // In fullscreen this would be the mode the game itself has set, not the desktop's.
        desktopWidth_ = current->width;
        desktopHeight_ = current->height;
        desktopRefreshRate_ = current->refreshRate;
    }
}

bool Display::videoModeExists(int width, int height, int refreshRate) const {
    for (const VideoMode& mode : videoModes_) {
        if (mode.width != width || mode.height != height) continue;
        // 0 = display default: any refresh rate at that resolution will do.
        if (refreshRate == kDisplayDefaultRefreshRate || mode.refreshRate == refreshRate) return true;
    }
    return false;
}

void Display::applyWindow(const Settings& settings) {
    // Leave fullscreen/borderless first: both are raylib's own flags (FLAG_FULLSCREEN_MODE,
    // FLAG_BORDERLESS_WINDOWED_MODE), each handled by ToggleFullscreen()/
    // ToggleBorderlessWindowed() internally (see rcore_desktop_glfw.c); going through
    // raylib's own Set/ClearWindowState keeps its internal screen/render size bookkeeping
    // (and HighDPI handling) correct.
    if (IsWindowFullscreen()) ClearWindowState(FLAG_FULLSCREEN_MODE);
    if (IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE)) ClearWindowState(FLAG_BORDERLESS_WINDOWED_MODE);

    SetWindowSize(settings.width, settings.height);

    if (GLFWmonitor* monitor = currentMonitor(); monitor != nullptr) {
        int monitorX = 0;
        int monitorY = 0;
        glfwGetMonitorPos(monitor, &monitorX, &monitorY);
        if (const GLFWvidmode* mode = glfwGetVideoMode(monitor); mode != nullptr) {
            const int x = monitorX + (mode->width - settings.width) / 2;
            const int y = monitorY + (mode->height - settings.height) / 2;
            SetWindowPosition(x, y);
        }
    }
}

void Display::applyBorderless() {
    if (IsWindowFullscreen()) ClearWindowState(FLAG_FULLSCREEN_MODE);
    if (!IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE)) SetWindowState(FLAG_BORDERLESS_WINDOWED_MODE);
}

bool Display::applyFullscreen(const Settings& settings) {
    refreshMonitorInfo();
    if (!videoModeExists(settings.width, settings.height, settings.refreshRate)) {
        return false;  // caller falls back to Borderless
    }

    // FLAG_BORDERLESS_WINDOWED_MODE and FLAG_FULLSCREEN_MODE are mutually exclusive in
    // raylib's own bookkeeping; leave borderless first if needed.
    if (IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE)) ClearWindowState(FLAG_BORDERLESS_WINDOWED_MODE);
    if (!IsWindowFullscreen()) {
        // Raylib's own ToggleFullscreen() only ever uses the monitor's current/native video
        // mode (it cannot pick an arbitrary resolution/refresh rate), but going through it
        // first sets FLAG_FULLSCREEN_MODE and the matching FramebufferSizeCallback codepath
        // raylib uses for fullscreen (plain physical pixels, no HighDPI logical scaling; see
        // rcore_desktop_glfw.c). The raw glfwSetWindowMonitor right after then overrides the
        // monitor/resolution/refresh rate to the one actually requested, while that flag (and
        // so the correct screen/render size bookkeeping) stays set from this call.
        SetWindowState(FLAG_FULLSCREEN_MODE);
    }

    GLFWwindow* window = glfwGetCurrentContext();
    GLFWmonitor* monitor = currentMonitor();
    if (window == nullptr || monitor == nullptr) return false;

    int refreshRate = settings.refreshRate;
    if (refreshRate == kDisplayDefaultRefreshRate) {
        // At the desktop's own resolution keep its rate; otherwise GLFW picks the highest one.
        const bool native = settings.width == desktopWidth_ && settings.height == desktopHeight_;
        refreshRate = native ? desktopRefreshRate_ : GLFW_DONT_CARE;
    }
    glfwSetWindowMonitor(window, monitor, 0, 0, settings.width, settings.height, refreshRate);
    return true;
}

bool Display::apply(const Settings& settings) {
    bool ok = true;
    switch (settings.mode) {
        case DisplayMode::Window:
            applyWindow(settings);
            break;
        case DisplayMode::Borderless:
            applyBorderless();
            break;
        case DisplayMode::Fullscreen:
            if (!applyFullscreen(settings)) {
                applyBorderless();
                ok = false;
            }
            break;
    }
    refreshMonitorInfo();
    setVsync(settings.vsync);
    setFpsLimit(settings.fpsLimit);
    return ok;
}

void Display::setVsync(bool enabled) {
    // Raw swap interval rather than raylib's FLAG_VSYNC_HINT: a mode switch above can call
    // raylib's own ToggleFullscreen()/ToggleBorderlessWindowed(), which end by forcing vsync
    // back on via glfwSwapInterval(1) whenever FLAG_VSYNC_HINT happens to be set (it is, from
    // game/app.cpp's SetConfigFlags call) -- applying it this way after every mode switch
    // keeps our own choice authoritative.
    glfwSwapInterval(enabled ? 1 : 0);
}

void Display::setFpsLimit(int fpsLimit) {
    // raylib: SetTargetFPS with a non-positive value means "unlimited" (no cap).
    SetTargetFPS(fpsLimit);
}

}  // namespace gridlock
