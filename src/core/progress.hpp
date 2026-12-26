#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace gridlock {

// One level's best stored run; see specs/08-menue-fortschritt-paket.md for the file format
// and the best-run merge rule applied by Progress::record.
struct LevelResult {
    int score = 0;
    int stars = 0;
    int hits = 0;
    long long timeMs = 0;
};

// Loaded/saved progress.json content: a best-run LevelResult per level id. Raylib-free
// (nlohmann/json is used only in progress.cpp) so it stays testable headlessly. Never
// throws: a missing, corrupt or newer-than-known file is handled by starting from an empty,
// in-memory state instead (see load()), so a broken save file never crashes the game.
class Progress {
public:
    // Loads path, tolerating every failure:
    //  - missing file: empty state, no message.
    //  - corrupt file (invalid JSON, wrong types, missing/invalid formatVersion): renamed to
    //    "<path>.bak" (replacing an older one), empty state, a message in messages().
    //  - a file that exists but cannot be read: like a newer version below.
    //  - a newer, unknown formatVersion: empty state kept in memory only, the file on disk
    //    is never touched (no rename, no later save()), a message in messages().
    // A single broken level entry inside an otherwise valid file is skipped, the rest of the
    // file still loads normally.
    static Progress load(const std::filesystem::path& path);

    // The best stored result for levelId, if any.
    std::optional<LevelResult> best(const std::string& levelId) const;

    // Merges result into the stored best for levelId: a higher score wins; a tied score
    // keeps the shorter time (that run's score/hits/timeMs then replace the stored ones).
    // Stars are kept as an independent maximum, regardless of which run "wins" the score.
    void record(const std::string& levelId, const LevelResult& result);

    // Writes the current state to this Progress's own path: a temp file in the same
    // directory (creating it first if needed), flushed, then renamed over the target. A
    // no-op returning true when load() saw a newer formatVersion (never writes in that
    // case). On any failure, error is set, the temp file is removed, and the file on disk is
    // left untouched.
    bool save(std::string& error) const;

    // Messages load() produced (a corrupt file renamed, a newer version ignored, ...), meant
    // for stderr; empty after an ordinary load.
    const std::vector<std::string>& messages() const { return messages_; }

private:
    std::filesystem::path path_;
    // levelId -> result; extraJson_[id] holds that level's unrecognized JSON fields (if any),
    // serialized as a JSON object text (e.g. "{}"), round-tripped through save() unexamined.
    std::unordered_map<std::string, LevelResult> levels_;
    std::unordered_map<std::string, std::string> extraJson_;
    bool writable_ = true;
    std::vector<std::string> messages_;
};

// Resolves the progress.json path: an absolute xdgDataHome wins (a relative or empty value
// is ignored); else an absolute home gives "<home>/.local/share/gridlockd/progress.json";
// else std::nullopt (the caller then plays without saving, with one stderr message).
std::optional<std::filesystem::path> progressPath(const std::optional<std::string>& xdgDataHome,
                                                    const std::optional<std::string>& home);

// Convenience wrapper around progressPath() that reads the real $XDG_DATA_HOME/$HOME.
std::optional<std::filesystem::path> defaultProgressPath();

}  // namespace gridlock
