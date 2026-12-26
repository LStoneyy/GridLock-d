#include "core/settings.hpp"

#include <cstdlib>
#include <limits>

#include <nlohmann/json.hpp>

#include "core/atomic_file.hpp"

namespace gridlock {

namespace {

constexpr int kCurrentFormatVersion = 1;

using Json = nlohmann::json;

bool isIntIn(const Json& j, long long min, long long max) {
    if (!j.is_number_integer()) return false;
    if (j.is_number_unsigned() && j.get<unsigned long long>() > static_cast<unsigned long long>(max)) return false;
    const long long value = j.get<long long>();
    return value >= min && value <= max;
}

// Reads one int field, falling back to its own default (not treated as corrupt) when it is
// missing, the wrong type or out of [min, max].
int readIntOr(const Json& root, const char* key, int fallback, long long min, long long max) {
    if (!root.contains(key) || !isIntIn(root.at(key), min, max)) return fallback;
    return root.at(key).get<int>();
}

bool readBoolOr(const Json& root, const char* key, bool fallback) {
    if (!root.contains(key) || !root.at(key).is_boolean()) return fallback;
    return root.at(key).get<bool>();
}

const char* scalingToString(ScalingMode scaling) {
    return scaling == ScalingMode::Fit ? "fit" : "integer";
}

ScalingMode scalingFromString(const std::string& text, ScalingMode fallback) {
    if (text == "integer") return ScalingMode::Integer;
    if (text == "fit") return ScalingMode::Fit;
    return fallback;
}

const char* modeToString(DisplayMode mode) {
    switch (mode) {
        case DisplayMode::Window: return "window";
        case DisplayMode::Borderless: return "borderless";
        case DisplayMode::Fullscreen: return "fullscreen";
    }
    return "window";
}

DisplayMode modeFromString(const std::string& text, DisplayMode fallback) {
    if (text == "window") return DisplayMode::Window;
    if (text == "borderless") return DisplayMode::Borderless;
    if (text == "fullscreen") return DisplayMode::Fullscreen;
    return fallback;
}

bool moveToBackup(const std::filesystem::path& path, const std::filesystem::path& bak) {
    std::error_code ec;
    std::filesystem::rename(path, bak, ec);
    return !ec;
}

}  // namespace

SettingsFile SettingsFile::load(const std::filesystem::path& path) {
    SettingsFile file;
    file.path_ = path;
    const Settings defaults;

    try {
        std::error_code existsEc;
        const bool exists = std::filesystem::exists(path, existsEc);
        if (!exists && !existsEc) {
            return file;  // missing file: defaults, no message
        }

        const std::optional<std::string> content = readRegularFile(path);
        if (!content.has_value()) {
            file.writable_ = false;
            file.messages_.push_back("settings: could not read " + path.string() + ", using defaults");
            return file;
        }

        const Json root = Json::parse(*content, nullptr, false);
        const bool corrupt = root.is_discarded() || !root.is_object() || !root.contains("formatVersion") ||
                              !root.at("formatVersion").is_number_integer() ||
                              isIntIn(root.at("formatVersion"), std::numeric_limits<long long>::min(), 0);
        if (corrupt) {
            std::filesystem::path bak = path;
            bak += ".bak";
            file.writable_ = moveToBackup(path, bak);
            file.messages_.push_back("settings: " + path.string() + " is corrupt, " +
                                      (file.writable_ ? "moved to " + bak.string() + ", using defaults"
                                                       : "using defaults without saving"));
            return file;
        }

        if (!isIntIn(root.at("formatVersion"), 1, kCurrentFormatVersion)) {
            file.writable_ = false;
            file.messages_.push_back("settings: " + path.string() + " has a newer format version (" +
                                      root.at("formatVersion").dump() + "), using defaults without saving");
            return file;
        }

        Settings settings;
        if (root.contains("mode") && root.at("mode").is_string()) {
            settings.mode = modeFromString(root.at("mode").get<std::string>(), defaults.mode);
        }
        settings.width = readIntOr(root, "width", defaults.width, 1, std::numeric_limits<int>::max());
        settings.height = readIntOr(root, "height", defaults.height, 1, std::numeric_limits<int>::max());
        settings.refreshRate = readIntOr(root, "refreshRate", defaults.refreshRate, 0, 2000);
        settings.fpsLimit = readIntOr(root, "fpsLimit", defaults.fpsLimit, 0, 2000);
        settings.vsync = readBoolOr(root, "vsync", defaults.vsync);
        settings.showFps = readBoolOr(root, "showFps", defaults.showFps);
        if (root.contains("scaling") && root.at("scaling").is_string()) {
            settings.scaling = scalingFromString(root.at("scaling").get<std::string>(), defaults.scaling);
        }
        file.settings_ = settings;
    } catch (...) {
        // Must never throw; leave whatever is on disk alone.
        file = SettingsFile{};
        file.path_ = path;
        file.writable_ = false;
        file.messages_.push_back("settings: unexpected error reading " + path.string() + ", using defaults");
    }

    return file;
}

bool SettingsFile::save(std::string& error) const {
    error.clear();
    if (path_.empty()) {
        // No usable path was ever configured (see core/app.cpp): a benign no-op, same as the
        // "loaded from a newer format version" case below.
        return true;
    }
    if (!writable_) {
        // Loaded from a newer, unknown format version (or an unreadable/non-regular file):
        // never write or rename (see load()).
        return true;
    }

    try {
        Json root = Json::object();
        root["formatVersion"] = kCurrentFormatVersion;
        root["mode"] = modeToString(settings_.mode);
        root["width"] = settings_.width;
        root["height"] = settings_.height;
        root["refreshRate"] = settings_.refreshRate;
        root["fpsLimit"] = settings_.fpsLimit;
        root["vsync"] = settings_.vsync;
        root["showFps"] = settings_.showFps;
        root["scaling"] = scalingToString(settings_.scaling);
        return writeAtomic(path_, root.dump(2), error);
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    } catch (...) {
        error = "unknown error while saving settings";
        return false;
    }
}

std::optional<std::filesystem::path> settingsPath(const std::optional<std::string>& xdgConfigHome,
                                                   const std::optional<std::string>& home) {
    if (xdgConfigHome.has_value() && !xdgConfigHome->empty()) {
        const std::filesystem::path p(*xdgConfigHome);
        if (p.is_absolute()) return p / "gridlockd" / "settings.json";
    }
    if (home.has_value() && !home->empty()) {
        const std::filesystem::path p(*home);
        if (p.is_absolute()) return p / ".config" / "gridlockd" / "settings.json";
    }
    return std::nullopt;
}

namespace {
std::optional<std::string> getenvOpt(const char* name) {
    const char* value = std::getenv(name);
    if (value == nullptr) return std::nullopt;
    return std::string(value);
}
}  // namespace

std::optional<std::filesystem::path> defaultSettingsPath() {
    return settingsPath(getenvOpt("XDG_CONFIG_HOME"), getenvOpt("HOME"));
}

}  // namespace gridlock
