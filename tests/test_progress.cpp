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

#include "core/progress.hpp"

using gridlock::LevelResult;
using gridlock::Progress;
using gridlock::progressPath;

namespace {

class TempDir {
public:
    TempDir() {
        static std::atomic<int> counter{0};
        const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
        path_ = std::filesystem::temp_directory_path() /
                ("gridlockd_test_progress_" + std::to_string(now) + "_" + std::to_string(counter++));
        std::filesystem::create_directories(path_);
    }
    ~TempDir() {
        std::error_code ec;
        std::filesystem::remove_all(path_, ec);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;

    const std::filesystem::path& path() const { return path_; }
    std::filesystem::path file(const std::string& name = "progress.json") const { return path_ / name; }

    void write(const std::string& content, const std::string& name = "progress.json") const {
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

TEST_CASE("Progress::load of a missing file starts empty with no message") {
    TempDir dir;
    const Progress progress = Progress::load(dir.file());
    CHECK_FALSE(progress.best("any").has_value());
    CHECK(progress.messages().empty());
}

TEST_CASE("Progress::load of a valid file reads its entries") {
    TempDir dir;
    dir.write(R"({"formatVersion": 1, "levels": {
        "001-first-exit": {"score": 1000, "stars": 3, "hits": 0, "timeMs": 7420}
    }})");

    const Progress progress = Progress::load(dir.file());
    CHECK(progress.messages().empty());
    const auto best = progress.best("001-first-exit");
    REQUIRE(best.has_value());
    CHECK(best->score == 1000);
    CHECK(best->stars == 3);
    CHECK(best->hits == 0);
    CHECK(best->timeMs == 7420);
    CHECK_FALSE(progress.best("unknown-level").has_value());
}

TEST_CASE("Progress::load of a corrupt file renames it to .bak and starts empty") {
    TempDir dir;
    dir.write("{ not valid json at all");

    const Progress progress = Progress::load(dir.file());
    CHECK_FALSE(progress.best("any").has_value());
    REQUIRE_FALSE(progress.messages().empty());
    CHECK_FALSE(std::filesystem::exists(dir.file()));
    CHECK(std::filesystem::exists(dir.file("progress.json.bak")));
}

TEST_CASE("Progress::load replaces an older .bak file") {
    TempDir dir;
    dir.write("{ not valid json at all");
    dir.write("stale backup content", "progress.json.bak");

    Progress::load(dir.file());
    std::ifstream in(dir.file("progress.json.bak"), std::ios::binary);
    std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(content == "{ not valid json at all");
}

TEST_CASE("Progress::load of missing/invalid formatVersion is treated as corrupt") {
    TempDir dir;
    dir.write(R"({"levels": {}})");  // missing formatVersion
    Progress::load(dir.file());
    CHECK(std::filesystem::exists(dir.file("progress.json.bak")));
}

TEST_CASE("Progress::load of a newer formatVersion starts empty and never touches the file") {
    TempDir dir;
    const std::string original = R"({"formatVersion": 999, "levels": {"x": {"score": 1, "stars": 1, "hits": 0, "timeMs": 1}}})";
    dir.write(original);

    const Progress progress = Progress::load(dir.file());
    CHECK_FALSE(progress.best("x").has_value());
    REQUIRE_FALSE(progress.messages().empty());

    std::string error;
    CHECK(progress.save(error));  // no-op, must report success without writing
    CHECK(error.empty());

    std::ifstream in(dir.file(), std::ios::binary);
    std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(content == original);  // untouched byte for byte
    CHECK_FALSE(std::filesystem::exists(dir.file("progress.json.bak")));
}

TEST_CASE("Progress keeps unknown level ids through load and save") {
    TempDir dir;
    dir.write(R"({"formatVersion": 1, "levels": {
        "999-unknown-level": {"score": 500, "stars": 2, "hits": 1, "timeMs": 3000}
    }})");

    Progress progress = Progress::load(dir.file());
    std::string error;
    REQUIRE(progress.save(error));
    CHECK(error.empty());

    const Progress reloaded = Progress::load(dir.file());
    const auto best = reloaded.best("999-unknown-level");
    REQUIRE(best.has_value());
    CHECK(best->score == 500);
}

TEST_CASE("Progress keeps unknown extra fields on a level entry through load and save") {
    TempDir dir;
    dir.write(R"({"formatVersion": 1, "levels": {
        "001-first-exit": {"score": 1000, "stars": 3, "hits": 0, "timeMs": 7420, "note": "hi"}
    }})");

    Progress progress = Progress::load(dir.file());
    std::string error;
    REQUIRE(progress.save(error));

    std::ifstream in(dir.file(), std::ios::binary);
    std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(content.find("\"note\"") != std::string::npos);
    CHECK(content.find("hi") != std::string::npos);
}

TEST_CASE("Progress::load does not crash on a single broken level entry, others still load") {
    TempDir dir;
    dir.write(R"({"formatVersion": 1, "levels": {
        "good": {"score": 100, "stars": 1, "hits": 0, "timeMs": 10},
        "broken": {"score": "not a number"}
    }})");

    const Progress progress = Progress::load(dir.file());
    CHECK(progress.best("good").has_value());
    CHECK_FALSE(progress.best("broken").has_value());
}

TEST_CASE("Progress::record: higher score wins") {
    Progress progress;
    progress.record("lvl", LevelResult{500, 1, 2, 5000});
    progress.record("lvl", LevelResult{800, 2, 1, 6000});
    const auto best = progress.best("lvl");
    REQUIRE(best.has_value());
    CHECK(best->score == 800);
    CHECK(best->hits == 1);
    CHECK(best->timeMs == 6000);
    CHECK(best->stars == 2);  // max of 1 and 2
}

TEST_CASE("Progress::record: a lower score never overwrites the run, but stars still track the max") {
    Progress progress;
    progress.record("lvl", LevelResult{800, 1, 1, 6000});
    progress.record("lvl", LevelResult{500, 3, 2, 5000});
    const auto best = progress.best("lvl");
    REQUIRE(best.has_value());
    CHECK(best->score == 800);
    CHECK(best->timeMs == 6000);
    CHECK(best->stars == 3);  // max of 1 and 3, even though that run's score lost
}

TEST_CASE("Progress::record: a tied score keeps the shorter time") {
    Progress progress;
    progress.record("lvl", LevelResult{800, 1, 2, 6000});
    progress.record("lvl", LevelResult{800, 1, 1, 4000});
    const auto best = progress.best("lvl");
    REQUIRE(best.has_value());
    CHECK(best->timeMs == 4000);
    CHECK(best->hits == 1);
}

TEST_CASE("Progress::record: a tied score with a longer (or equal) time does not replace the run") {
    Progress progress;
    progress.record("lvl", LevelResult{800, 1, 1, 4000});
    progress.record("lvl", LevelResult{800, 1, 9, 5000});
    const auto best = progress.best("lvl");
    REQUIRE(best.has_value());
    CHECK(best->timeMs == 4000);
    CHECK(best->hits == 1);
}

TEST_CASE("Progress::save writes a file that Progress::load can read back") {
    TempDir dir;
    Progress progress;
    // save() needs a path; load an (absent) file first to pick one up, then record+save.
    progress = Progress::load(dir.file());
    progress.record("001-first-exit", LevelResult{1000, 3, 0, 7420});

    std::string error;
    REQUIRE(progress.save(error));
    CHECK(error.empty());

    const Progress reloaded = Progress::load(dir.file());
    const auto best = reloaded.best("001-first-exit");
    REQUIRE(best.has_value());
    CHECK(best->score == 1000);
    CHECK(best->stars == 3);
    CHECK(best->timeMs == 7420);
}

TEST_CASE("Progress::save creates its directory if needed") {
    TempDir dir;
    const std::filesystem::path nested = dir.path() / "nested" / "progress.json";
    Progress progress = Progress::load(nested);
    progress.record("lvl", LevelResult{1, 1, 0, 1});

    std::string error;
    REQUIRE(progress.save(error));
    CHECK(std::filesystem::exists(nested));
}

TEST_CASE("Progress::save fails cleanly when the directory is not writable" * doctest::skip(isRoot())) {
    TempDir dir;
    const std::filesystem::path readonlyDir = dir.path() / "ro";
    std::filesystem::create_directories(readonlyDir);
    std::filesystem::permissions(readonlyDir, std::filesystem::perms::owner_read | std::filesystem::perms::owner_exec);

    Progress progress = Progress::load(readonlyDir / "progress.json");
    progress.record("lvl", LevelResult{1, 1, 0, 1});

    std::string error;
    const bool ok = progress.save(error);
    std::filesystem::permissions(readonlyDir, std::filesystem::perms::owner_all);  // so TempDir can clean up
    CHECK_FALSE(ok);
    CHECK_FALSE(error.empty());
}

TEST_CASE("progressPath: an absolute XDG_DATA_HOME wins") {
    const auto path = progressPath(std::string("/tmp/xdg"), std::string("/home/user"));
    REQUIRE(path.has_value());
    CHECK(*path == std::filesystem::path("/tmp/xdg/gridlockd/progress.json"));
}

TEST_CASE("progressPath: a relative or empty XDG_DATA_HOME is ignored, falls back to HOME") {
    CHECK(progressPath(std::string("relative/path"), std::string("/home/user")) ==
          std::filesystem::path("/home/user/.local/share/gridlockd/progress.json"));
    CHECK(progressPath(std::string(""), std::string("/home/user")) ==
          std::filesystem::path("/home/user/.local/share/gridlockd/progress.json"));
    CHECK(progressPath(std::nullopt, std::string("/home/user")) ==
          std::filesystem::path("/home/user/.local/share/gridlockd/progress.json"));
}

TEST_CASE("progressPath: nullopt when neither is usable") {
    CHECK_FALSE(progressPath(std::nullopt, std::nullopt).has_value());
    CHECK_FALSE(progressPath(std::string(""), std::string("")).has_value());
    CHECK_FALSE(progressPath(std::string("relative"), std::string("also/relative")).has_value());
}

TEST_CASE("Progress: numbers out of range are broken entries, not truncated ones") {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "gridlockd-progress-range";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    const std::filesystem::path path = dir / "progress.json";
    std::ofstream(path) << R"({"formatVersion": 1, "levels": {
        "001-a": {"score": 4294967396, "stars": 3, "hits": 0, "timeMs": 1},
        "002-b": {"score": 900, "stars": 7, "hits": 0, "timeMs": 1},
        "003-c": {"score": 900, "stars": 2, "hits": 1, "timeMs": 1}}})";
    const Progress progress = Progress::load(path);
    CHECK_FALSE(progress.best("001-a").has_value());
    CHECK_FALSE(progress.best("002-b").has_value());
    CHECK(progress.best("003-c").has_value());

    // 2^32 + 1 must not be mistaken for version 1.
    const std::string future = R"({"formatVersion": 4294967297, "levels": {}})";
    std::ofstream(path) << future;
    Progress newer = Progress::load(path);
    newer.record("001-a", LevelResult{1000, 3, 0, 1});
    std::string error;
    CHECK(newer.save(error));
    std::ifstream in(path);
    CHECK(std::string(std::istreambuf_iterator<char>(in), {}) == future);
    in.close();
    std::filesystem::remove_all(dir);
}

TEST_CASE("Progress: an unreadable file is never replaced" * doctest::skip(isRoot())) {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "gridlockd-progress-unreadable";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    const std::filesystem::path path = dir / "progress.json";
    const std::string content = R"({"formatVersion": 1, "levels": {}})";
    std::ofstream(path) << content;
    std::filesystem::permissions(path, std::filesystem::perms::none);

    Progress progress = Progress::load(path);
    CHECK(progress.messages().size() == 1);
    progress.record("001-a", LevelResult{1000, 3, 0, 1});
    std::string error;
    CHECK(progress.save(error));

    std::filesystem::permissions(path, std::filesystem::perms::owner_all);
    std::ifstream in(path);
    CHECK(std::string(std::istreambuf_iterator<char>(in), {}) == content);
    in.close();
    std::filesystem::remove_all(dir);
}

TEST_CASE("Progress: a named pipe or a directory in place of the file neither blocks nor gets replaced") {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "gridlockd-progress-odd";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir / "directory");
    REQUIRE(mkfifo((dir / "pipe").c_str(), 0600) == 0);
    for (const char* name : {"pipe", "directory"}) {
        Progress progress = Progress::load(dir / name);
        CHECK(progress.messages().size() == 1);
        std::string error;
        CHECK(progress.save(error));
    }
    CHECK(std::filesystem::is_fifo(dir / "pipe"));
    CHECK(std::filesystem::is_directory(dir / "directory"));
    std::filesystem::remove_all(dir);
}
