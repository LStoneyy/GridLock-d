#pragma once

#include <filesystem>

namespace gridlock {

// The directory containing the running executable, resolved via /proc/self/exe. Falls back
// to the current working directory if that cannot be read (e.g. non-Linux, sandboxed).
std::filesystem::path executableDir();

// Resolves the data directory, trying in order:
//   1. $GRIDLOCKD_DATA_DIR, if set and non-empty.
//   2. <exe-dir>/data
//   3. <exe-dir>/../share/gridlockd
// Returns the first candidate that exists as a directory, or candidate 2 (unchecked) if
// none do; callers must handle a missing directory themselves.
std::filesystem::path resolveDataDir();

}  // namespace gridlock
