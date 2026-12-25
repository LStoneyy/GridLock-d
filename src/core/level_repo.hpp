#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "core/level.hpp"

namespace gridlock {

// Result of loadLevels: levels holds every level that parsed and validated successfully
// (parseLevel), sorted by number then file name, with duplicate numbers resolved (see
// loadLevels); errors lists every problem found, one entry per invalid file (each already
// formatted by parseLevel) plus one entry per duplicate level number.
struct LevelRepo {
    std::vector<Level> levels;
    std::vector<std::string> errors;
};

// Loads every "*.json" file directly inside dir (non-recursive; other extensions are
// silently ignored), parsing each with parseLevel. The valid ones are sorted by number, then
// by file name. If two or more files share the same number, an error is reported for each of
// them beyond the first (by file name), naming the file that was kept instead; only that
// first file is kept, the others are dropped from levels (but still counted once each as an
// error). A missing or unreadable directory is reported as a single error; this never throws.
LevelRepo loadLevels(const std::filesystem::path& dir);

}  // namespace gridlock
