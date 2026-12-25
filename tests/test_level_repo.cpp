#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

#include <doctest/doctest.h>

#include "core/level_repo.hpp"

using gridlock::LevelRepo;
using gridlock::loadLevels;

namespace {

// A temporary, unique, empty directory for one test; removed (recursively) on destruction,
// even if the test fails or throws.
class TempDir {
public:
    TempDir() {
        static std::atomic<int> counter{0};
        const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
        path_ = std::filesystem::temp_directory_path() /
                ("gridlockd_test_level_repo_" + std::to_string(now) + "_" + std::to_string(counter++));
        std::filesystem::create_directories(path_);
    }
    ~TempDir() {
        std::error_code ec;
        std::filesystem::remove_all(path_, ec);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;

    const std::filesystem::path& path() const { return path_; }

    void write(const std::string& fileName, const std::string& content) const {
        std::ofstream out(path_ / fileName, std::ios::binary);
        out << content;
    }

private:
    std::filesystem::path path_;
};

std::string makeLevelJson(const std::string& name) {
    return R"({
      "formatVersion": 1, "name": ")" + name + R"(", "size": [100, 100], "parTime": 10,
      "start": {"pos": [20,20], "angle": 0}, "exit": {"pos": [80,80], "size": [36,28]},
      "cars": [], "walls": []
    })";
}

}  // namespace

TEST_CASE("loadLevels reports an error for a missing directory, does not throw") {
    const std::filesystem::path missing =
        std::filesystem::temp_directory_path() / "gridlockd_test_level_repo_missing_dir_xyz";
    std::error_code ec;
    std::filesystem::remove_all(missing, ec);

    const LevelRepo repo = loadLevels(missing);
    CHECK(repo.levels.empty());
    REQUIRE_FALSE(repo.errors.empty());
}

TEST_CASE("loadLevels ignores non-json files and sorts by number then file name") {
    TempDir dir;
    dir.write("010-b.json", makeLevelJson("B"));
    dir.write("002-a.json", makeLevelJson("A"));
    dir.write("0100-c.json", makeLevelJson("C"));
    dir.write("1000-d.json", makeLevelJson("D"));
    dir.write("readme.txt", "not a level");

    const LevelRepo repo = loadLevels(dir.path());
    REQUIRE(repo.levels.size() == 4);
    CHECK(repo.levels[0].name == "A");
    CHECK(repo.levels[0].number == 2);
    CHECK(repo.levels[1].name == "B");
    CHECK(repo.levels[1].number == 10);
    CHECK(repo.levels[2].name == "C");
    CHECK(repo.levels[2].number == 100);
    CHECK(repo.levels[3].name == "D");
    CHECK(repo.levels[3].number == 1000);
}

TEST_CASE("loadLevels reports duplicate numbers and keeps only the first file by name") {
    TempDir dir;
    dir.write("003-b.json", makeLevelJson("B"));
    dir.write("003-a.json", makeLevelJson("A"));

    const LevelRepo repo = loadLevels(dir.path());
    REQUIRE(repo.levels.size() == 1);
    CHECK(repo.levels[0].name == "A");

    bool found = false;
    for (const std::string& error : repo.errors) {
        if (error.find("003-b.json") != std::string::npos && error.find("duplicate") != std::string::npos &&
            error.find("003-a.json") != std::string::npos) {
            found = true;
        }
    }
    CHECK(found);
}

TEST_CASE("one broken level does not prevent the others from loading") {
    TempDir dir;
    dir.write("001-good.json", makeLevelJson("Good"));
    dir.write("002-broken.json", "{ this is not valid json");
    dir.write("003-also-good.json", makeLevelJson("AlsoGood"));

    const LevelRepo repo = loadLevels(dir.path());
    REQUIRE(repo.levels.size() == 2);
    CHECK(repo.levels[0].name == "Good");
    CHECK(repo.levels[1].name == "AlsoGood");

    bool foundBrokenError = false;
    for (const std::string& error : repo.errors) {
        if (error.find("002-broken.json") != std::string::npos) foundBrokenError = true;
    }
    CHECK(foundBrokenError);
}

TEST_CASE("500 generated levels load quickly and all come back valid") {
    TempDir dir;
    for (int i = 0; i < 500; ++i) {
        char fileName[64];
        std::snprintf(fileName, sizeof(fileName), "%03d-level.json", i + 1);
        dir.write(fileName, makeLevelJson("L" + std::to_string(i)));
    }

    const auto startTime = std::chrono::steady_clock::now();
    const LevelRepo repo = loadLevels(dir.path());
    const auto elapsed = std::chrono::steady_clock::now() - startTime;

    CHECK(repo.errors.empty());
    REQUIRE(repo.levels.size() == 500);

    // Only asserted in a Release-ish build (no sanitizers slowing things down): see
    // specs/03-level-system.md's "Tests" section.
#ifdef NDEBUG
    const double seconds = std::chrono::duration<double>(elapsed).count();
    CHECK(seconds < 1.0);
#endif
}
