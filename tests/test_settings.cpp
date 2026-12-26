#include <sys/stat.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

#ifndef _WIN32
#include <unistd.h>
#endif

#include <doctest/doctest.h>

#include "core/settings.hpp"

using gridlock::DisplayMode;
using gridlock::ScalingMode;
using gridlock::Settings;
using gridlock::SettingsFile;
using gridlock::settingsPath;

namespace {

class TempDir {
public:
    TempDir() {
        static std::atomic<int> counter{0};
        const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
        path_ = std::filesystem::temp_directory_path() /
                ("gridlockd_test_settings_" + std::to_string(now) + "_" + std::to_string(counter++));
        std::filesystem::create_directories(path_);
    }
    ~TempDir() {
        std::error_code ec;
        std::filesystem::remove_all(path_, ec);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;

    const std::filesystem::path& path() const { return path_; }
    std::filesystem::path file(const std::string& name = "settings.json") const { return path_ / name; }

    void write(const std::string& content, const std::string& name = "settings.json") const {
        std::ofstream out(file(name), std::ios::binary);
        out << content;
    }

private:
    std::filesystem::path path_;
};

bool isRoot() {
#ifdef _WIN32
    return false;
#else
    return geteuid() == 0;
#endif
}

}  // namespace

TEST_CASE("SettingsFile::load of a missing file starts with defaults, no message") {
    TempDir dir;
    const SettingsFile file = SettingsFile::load(dir.file());
    CHECK(file.settings() == Settings{});
    CHECK(file.messages().empty());
}

TEST_CASE("SettingsFile::load of a valid file reads every field") {
    TempDir dir;
    dir.write(R"({"formatVersion": 1, "mode": "fullscreen", "width": 1920, "height": 1080,
        "refreshRate": 144, "fpsLimit": 60, "vsync": false, "showFps": true, "scaling": "fit"})");

    const SettingsFile file = SettingsFile::load(dir.file());
    CHECK(file.messages().empty());
    const Settings& s = file.settings();
    CHECK(s.mode == DisplayMode::Fullscreen);
    CHECK(s.width == 1920);
    CHECK(s.height == 1080);
    CHECK(s.refreshRate == 144);
    CHECK(s.fpsLimit == 60);
    CHECK_FALSE(s.vsync);
    CHECK(s.showFps);
    CHECK(s.scaling == ScalingMode::Fit);
}

TEST_CASE("SettingsFile::load: readable strings for mode and scaling round-trip") {
    TempDir dir;
    Settings s;
    s.mode = DisplayMode::Borderless;
    s.scaling = ScalingMode::Fit;
    SettingsFile file = SettingsFile::load(dir.file());
    file.setSettings(s);
    std::string error;
    REQUIRE(file.save(error));

    std::ifstream in(dir.file(), std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(text.find("\"mode\": \"borderless\"") != std::string::npos);
    CHECK(text.find("\"scaling\": \"fit\"") != std::string::npos);

    const SettingsFile reloaded = SettingsFile::load(dir.file());
    CHECK(reloaded.settings().mode == DisplayMode::Borderless);
    CHECK(reloaded.settings().scaling == ScalingMode::Fit);
}

TEST_CASE("SettingsFile::load: a single invalid field falls back to its own default, the rest is kept") {
    TempDir dir;
    dir.write(R"({"formatVersion": 1, "mode": "bogus", "width": -5, "height": 900,
        "refreshRate": 60, "fpsLimit": 99999, "vsync": "nope", "showFps": true})");

    const SettingsFile file = SettingsFile::load(dir.file());
    CHECK(file.messages().empty());  // per-field fallback is not treated as corrupt
    const Settings defaults;
    const Settings& s = file.settings();
    CHECK(s.mode == defaults.mode);        // "bogus" -> default
    CHECK(s.width == defaults.width);      // -5 out of range -> default
    CHECK(s.height == 900);                // valid, kept
    CHECK(s.refreshRate == 60);            // valid, kept
    CHECK(s.fpsLimit == defaults.fpsLimit);  // out of range -> default
    CHECK(s.vsync == defaults.vsync);      // wrong type -> default
    CHECK(s.showFps);                      // valid, kept
}

TEST_CASE("SettingsFile::load of a corrupt file renames it to .bak and starts with defaults") {
    TempDir dir;
    dir.write("{ not valid json at all");

    const SettingsFile file = SettingsFile::load(dir.file());
    CHECK(file.settings() == Settings{});
    REQUIRE_FALSE(file.messages().empty());
    CHECK_FALSE(std::filesystem::exists(dir.file()));
    CHECK(std::filesystem::exists(dir.file("settings.json.bak")));
}

TEST_CASE("SettingsFile::load of missing/invalid formatVersion is treated as corrupt") {
    TempDir dir;
    dir.write(R"({"mode": "window"})");  // missing formatVersion
    SettingsFile::load(dir.file());
    CHECK(std::filesystem::exists(dir.file("settings.json.bak")));
}

TEST_CASE("SettingsFile::load of a newer formatVersion starts with defaults and never writes") {
    TempDir dir;
    const std::string original = R"({"formatVersion": 999, "mode": "fullscreen"})";
    dir.write(original);

    SettingsFile file = SettingsFile::load(dir.file());
    CHECK(file.settings() == Settings{});
    REQUIRE_FALSE(file.messages().empty());

    file.settings().showFps = true;  // even a later in-memory change...
    std::string error;
    CHECK(file.save(error));  // ...must still be a no-op reporting success
    CHECK(error.empty());

    std::ifstream in(dir.file(), std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(text == original);
}

TEST_CASE("SettingsFile::save writes a file that SettingsFile::load can read back") {
    TempDir dir;
    SettingsFile file = SettingsFile::load(dir.file());
    Settings s = file.settings();
    s.width = 1600;
    s.height = 900;
    s.fpsLimit = 120;
    file.setSettings(s);

    std::string error;
    REQUIRE(file.save(error));
    CHECK(error.empty());

    const SettingsFile reloaded = SettingsFile::load(dir.file());
    CHECK(reloaded.settings().width == 1600);
    CHECK(reloaded.settings().height == 900);
    CHECK(reloaded.settings().fpsLimit == 120);
}

TEST_CASE("SettingsFile::save creates its directory if needed") {
    TempDir dir;
    const std::filesystem::path nested = dir.path() / "nested" / "settings.json";
    SettingsFile file = SettingsFile::load(nested);
    std::string error;
    REQUIRE(file.save(error));
    CHECK(std::filesystem::exists(nested));
}

TEST_CASE("SettingsFile::save is a no-op without throwing when no path was ever configured") {
    SettingsFile file;  // default-constructed: empty path_, as App uses when no XDG dir works
    std::string error;
    CHECK(file.save(error));
    CHECK(error.empty());
}

TEST_CASE("SettingsFile::save fails cleanly when the directory is not writable" * doctest::skip(isRoot())) {
    TempDir dir;
    const std::filesystem::path readonlyDir = dir.path() / "ro";
    std::filesystem::create_directories(readonlyDir);
    std::filesystem::permissions(readonlyDir, std::filesystem::perms::owner_read | std::filesystem::perms::owner_exec);

    SettingsFile file = SettingsFile::load(readonlyDir / "settings.json");
    std::string error;
    const bool ok = file.save(error);
    std::filesystem::permissions(readonlyDir, std::filesystem::perms::owner_all);  // so TempDir can clean up
    CHECK_FALSE(ok);
    CHECK_FALSE(error.empty());
}

TEST_CASE("SettingsFile: a named pipe or a directory in place of the file neither blocks nor gets replaced") {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "gridlockd-settings-odd";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir / "directory");
    REQUIRE(mkfifo((dir / "pipe").c_str(), 0600) == 0);
    for (const char* name : {"pipe", "directory"}) {
        SettingsFile file = SettingsFile::load(dir / name);
        CHECK(file.messages().size() == 1);
        std::string error;
        CHECK(file.save(error));
    }
    CHECK(std::filesystem::is_fifo(dir / "pipe"));
    CHECK(std::filesystem::is_directory(dir / "directory"));
    std::filesystem::remove_all(dir);
}

TEST_CASE("settingsPath: an absolute XDG_CONFIG_HOME wins") {
    const auto path = settingsPath(std::string("/tmp/xdg-config"), std::string("/home/user"));
    REQUIRE(path.has_value());
    CHECK(*path == std::filesystem::path("/tmp/xdg-config/gridlockd/settings.json"));
}

TEST_CASE("settingsPath: a relative or empty XDG_CONFIG_HOME is ignored, falls back to HOME") {
    CHECK(settingsPath(std::string("relative/path"), std::string("/home/user")) ==
          std::filesystem::path("/home/user/.config/gridlockd/settings.json"));
    CHECK(settingsPath(std::string(""), std::string("/home/user")) ==
          std::filesystem::path("/home/user/.config/gridlockd/settings.json"));
    CHECK(settingsPath(std::nullopt, std::string("/home/user")) ==
          std::filesystem::path("/home/user/.config/gridlockd/settings.json"));
}

TEST_CASE("settingsPath: nullopt when neither is usable") {
    CHECK_FALSE(settingsPath(std::nullopt, std::nullopt).has_value());
    CHECK_FALSE(settingsPath(std::string(""), std::string("")).has_value());
    CHECK_FALSE(settingsPath(std::string("relative"), std::string("also/relative")).has_value());
}
