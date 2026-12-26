#include "core/progress.hpp"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <sstream>
#include <system_error>

#include <nlohmann/json.hpp>

namespace gridlock {

namespace {

constexpr int kCurrentFormatVersion = 1;

using Json = nlohmann::json;

// A whole number within [min, max]; anything else counts as broken instead of being truncated.
bool isIntIn(const Json& j, long long min, long long max) {
    if (!j.is_number_integer()) return false;
    if (j.is_number_unsigned() && j.get<unsigned long long>() > static_cast<unsigned long long>(max)) return false;
    const long long value = j.get<long long>();
    return value >= min && value <= max;
}

// Moves a file that cannot be used out of the way; rename replaces an older .bak.
bool moveToBackup(const std::filesystem::path& path, const std::filesystem::path& bak) {
    std::error_code ec;
    std::filesystem::rename(path, bak, ec);
    return !ec;
}

// Reads one level's JSON entry into result; returns false (entry skipped, not crashed) if it
// is not an object or any of the four known fields is missing or the wrong type.
bool readLevelResult(const Json& entry, LevelResult& result) {
    if (!entry.is_object()) return false;
    constexpr long long kMaxInt = std::numeric_limits<int>::max();
    if (!entry.contains("score") || !isIntIn(entry.at("score"), 0, kMaxInt)) return false;
    if (!entry.contains("stars") || !isIntIn(entry.at("stars"), 0, 3)) return false;
    if (!entry.contains("hits") || !isIntIn(entry.at("hits"), 0, kMaxInt)) return false;
    if (!entry.contains("timeMs") || !isIntIn(entry.at("timeMs"), 0, std::numeric_limits<long long>::max())) return false;
    result.score = entry.at("score").get<int>();
    result.stars = entry.at("stars").get<int>();
    result.hits = entry.at("hits").get<int>();
    result.timeMs = entry.at("timeMs").get<long long>();
    return true;
}

// Everything in entry besides the four known fields, as a dumped JSON object text; empty
// ("") when there is nothing extra, so extraJson_ can skip storing it.
std::string extraFieldsOf(Json entry) {
    entry.erase("score");
    entry.erase("stars");
    entry.erase("hits");
    entry.erase("timeMs");
    if (entry.empty()) return std::string();
    return entry.dump();
}

}  // namespace

Progress Progress::load(const std::filesystem::path& path) {
    Progress progress;
    progress.path_ = path;

    try {
        std::error_code existsEc;
        const bool exists = std::filesystem::exists(path, existsEc);
        if (!exists && !existsEc) {
            return progress;  // missing file: empty state, no message
        }

        // Something is there but cannot be read: never replace it with an empty state. The type
        // comes first, because opening a named pipe would block forever.
        std::ifstream in;
        if (std::filesystem::is_regular_file(path, existsEc)) in.open(path, std::ios::binary);
        if (!in.is_open()) {
            progress.writable_ = false;
            progress.messages_.push_back("progress: could not read " + path.string() + ", playing without saving");
            return progress;
        }
        std::ostringstream buf;
        buf << in.rdbuf();
        const std::string text = buf.str();

        const Json root = Json::parse(text, nullptr, false);
        const bool corrupt = root.is_discarded() || !root.is_object() || !root.contains("formatVersion") ||
                              !root.at("formatVersion").is_number_integer() ||
                              isIntIn(root.at("formatVersion"), std::numeric_limits<long long>::min(), 0) ||
                              (root.contains("levels") && !root.at("levels").is_object());
        if (corrupt) {
            std::filesystem::path bak = path;
            bak += ".bak";
            progress.writable_ = moveToBackup(path, bak);
            progress.messages_.push_back("progress: " + path.string() + " is corrupt, " +
                                          (progress.writable_ ? "moved to " + bak.string() + ", starting empty"
                                                              : "playing without saving"));
            return progress;
        }

        if (!isIntIn(root.at("formatVersion"), 1, kCurrentFormatVersion)) {
            progress.writable_ = false;
            progress.messages_.push_back("progress: " + path.string() + " has a newer format version (" +
                                          root.at("formatVersion").dump() + "), playing without saving");
            return progress;
        }

        if (root.contains("levels")) {
            for (const auto& [id, entry] : root.at("levels").items()) {
                LevelResult result;
                if (!readLevelResult(entry, result)) continue;  // one broken entry, skip it
                progress.levels_[id] = result;
                std::string extra = extraFieldsOf(entry);
                if (!extra.empty()) progress.extraJson_[id] = std::move(extra);
            }
        }
    } catch (...) {
        // Must never throw; leave whatever is on disk alone.
        progress = Progress{};
        progress.path_ = path;
        progress.writable_ = false;
        progress.messages_.push_back("progress: unexpected error reading " + path.string() + ", playing without saving");
    }

    return progress;
}

std::optional<LevelResult> Progress::best(const std::string& levelId) const {
    const auto it = levels_.find(levelId);
    if (it == levels_.end()) return std::nullopt;
    return it->second;
}

void Progress::record(const std::string& levelId, const LevelResult& result) {
    auto it = levels_.find(levelId);
    if (it == levels_.end()) {
        levels_[levelId] = result;
        return;
    }
    LevelResult& best = it->second;
    const bool better = result.score > best.score || (result.score == best.score && result.timeMs < best.timeMs);
    const int maxStars = best.stars > result.stars ? best.stars : result.stars;
    if (better) {
        best = result;
    }
    best.stars = maxStars;
}

bool Progress::save(std::string& error) const {
    error.clear();
    if (!writable_) {
        // Loaded from a newer, unknown format version: never write or rename (see load()).
        return true;
    }

    try {
        std::error_code ec;
        const std::filesystem::path dir = path_.parent_path();
        if (!dir.empty()) {
            std::filesystem::create_directories(dir, ec);
            if (ec && !std::filesystem::is_directory(dir)) {
                error = "could not create " + dir.string() + ": " + ec.message();
                return false;
            }
        }

        Json levelsObj = Json::object();
        for (const auto& [id, result] : levels_) {
            Json entry = Json::object();
            const auto extraIt = extraJson_.find(id);
            if (extraIt != extraJson_.end()) {
                const Json parsedExtra = Json::parse(extraIt->second, nullptr, false);
                if (!parsedExtra.is_discarded() && parsedExtra.is_object()) entry = parsedExtra;
            }
            entry["score"] = result.score;
            entry["stars"] = result.stars;
            entry["hits"] = result.hits;
            entry["timeMs"] = result.timeMs;
            levelsObj[id] = entry;
        }
        Json root = Json::object();
        root["formatVersion"] = kCurrentFormatVersion;
        root["levels"] = levelsObj;

        std::filesystem::path temp = path_;
        temp += ".tmp";
        {
            std::ofstream out(temp, std::ios::binary | std::ios::trunc);
            if (!out) {
                error = "could not open " + temp.string() + " for writing";
                return false;
            }
            const std::string text = root.dump(2);
            out.write(text.data(), static_cast<std::streamsize>(text.size()));
            out.flush();
            if (!out) {
                error = "could not write " + temp.string();
                std::error_code removeEc;
                std::filesystem::remove(temp, removeEc);
                return false;
            }
        }

        std::filesystem::rename(temp, path_, ec);
        if (ec) {
            error = "could not replace " + path_.string() + ": " + ec.message();
            std::error_code removeEc;
            std::filesystem::remove(temp, removeEc);
            return false;
        }
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    } catch (...) {
        error = "unknown error while saving progress";
        return false;
    }
}

std::optional<std::filesystem::path> progressPath(const std::optional<std::string>& xdgDataHome,
                                                    const std::optional<std::string>& home) {
    if (xdgDataHome.has_value() && !xdgDataHome->empty()) {
        const std::filesystem::path p(*xdgDataHome);
        if (p.is_absolute()) return p / "gridlockd" / "progress.json";
    }
    if (home.has_value() && !home->empty()) {
        const std::filesystem::path p(*home);
        if (p.is_absolute()) return p / ".local" / "share" / "gridlockd" / "progress.json";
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

std::optional<std::filesystem::path> defaultProgressPath() {
    return progressPath(getenvOpt("XDG_DATA_HOME"), getenvOpt("HOME"));
}

}  // namespace gridlock
