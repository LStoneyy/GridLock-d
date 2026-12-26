#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "core/viewport.hpp"

namespace gridlock {

enum class DisplayMode { Window, Borderless, Fullscreen };

// Everything the game's window/graphics setup needs; see game/display.hpp for how it is
// applied and game/screens/settings_screen.hpp for how it is edited. Raylib-free (this
// header and settings.cpp) so it stays testable headlessly, same as core/progress.hpp.
struct Settings {
    DisplayMode mode = DisplayMode::Window;
    // Window size in Window mode, or the chosen resolution in Fullscreen; ignored (native
    // resolution used instead) in Borderless.
    int width = 1280;
    int height = 720;
    // Hz; 0 = display default. Only used in Fullscreen (Window and Borderless always run at
    // the display's own refresh rate).
    int refreshRate = 0;
    // 0 = unlimited.
    int fpsLimit = 240;
    bool vsync = true;
    bool showFps = false;
    // How the canvas is fitted into the window (see core/viewport.hpp's ScalingMode).
    ScalingMode scaling = ScalingMode::Integer;

    friend bool operator==(const Settings&, const Settings&) = default;
};

// Loaded/saved settings.json content, with the same never-throws tolerance rules as
// core/progress.hpp's Progress (see Progress::load's own doc comment for the exact cases):
//  - missing file: defaults, no message.
//  - corrupt file (invalid JSON, not an object, missing/invalid formatVersion): renamed to
//    "<path>.bak" (replacing an older one), defaults, a message in messages().
//  - a file that exists but cannot be read, or isn't a regular file (e.g. a FIFO or a
//    directory): defaults, never written, a message in messages().
//  - a newer, unknown formatVersion: defaults kept in memory only, the file on disk is never
//    touched (no rename, no later save()), a message in messages().
// Unlike Progress, there is no per-entry map: a single field that is missing, the wrong type
// or out of range falls back to its own default silently, the rest of the file still applies
// (no message, no file rename -- this is not treated as "corrupt").
class SettingsFile {
public:
    static SettingsFile load(const std::filesystem::path& path);

    const Settings& settings() const { return settings_; }
    Settings& settings() { return settings_; }
    void setSettings(const Settings& settings) { settings_ = settings; }

    // Writes the current settings to this SettingsFile's own path, the same atomic
    // temp-file-then-rename way as Progress::save; a no-op returning true when load() saw a
    // newer formatVersion (never writes in that case). On any failure, error is set and the
    // file on disk is left untouched.
    bool save(std::string& error) const;

    const std::vector<std::string>& messages() const { return messages_; }

private:
    std::filesystem::path path_;
    Settings settings_;
    bool writable_ = true;
    std::vector<std::string> messages_;
};

// Resolves the settings.json path: an absolute xdgConfigHome wins (a relative or empty value
// is ignored); else an absolute home gives "<home>/.config/gridlockd/settings.json"; else
// std::nullopt (the caller then runs with defaults only, with one stderr message).
std::optional<std::filesystem::path> settingsPath(const std::optional<std::string>& xdgConfigHome,
                                                   const std::optional<std::string>& home);

// Convenience wrapper around settingsPath() that reads the real $XDG_CONFIG_HOME/$HOME.
std::optional<std::filesystem::path> defaultSettingsPath();

}  // namespace gridlock
