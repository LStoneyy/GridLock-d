#pragma once

#include <filesystem>
#include <optional>
#include <string>

// A tiny shared helper for the "load a small JSON file tolerantly, save it atomically"
// pattern used by both core/progress.hpp and core/settings.hpp: never throws, never blocks
// on something that isn't a plain file (e.g. a FIFO), and never leaves a half-written file
// on disk.

namespace gridlock {

// Whole content of path, or std::nullopt if it is not a regular file (checked first, so a
// FIFO is never opened: that could block forever) or could not be opened/read. Distinguishing
// "missing" from "exists but unreadable" is the caller's job (check std::filesystem::exists
// first); this always returns nullopt for either.
std::optional<std::string> readRegularFile(const std::filesystem::path& path);

// Writes content to a temp file beside path (creating path's parent directory first if
// needed), flushed, then renamed over path. On any failure, error is set, the temp file is
// removed, and path itself is left untouched.
bool writeAtomic(const std::filesystem::path& path, const std::string& content, std::string& error);

}  // namespace gridlock
