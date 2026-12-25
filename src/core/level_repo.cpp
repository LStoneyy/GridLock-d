#include "core/level_repo.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <system_error>

namespace gridlock {

namespace {

struct LoadedFile {
    std::string fileName;
    Level level;
};

}  // namespace

LevelRepo loadLevels(const std::filesystem::path& dir) {
    LevelRepo repo;

    std::error_code ec;
    const bool isDir = std::filesystem::is_directory(dir, ec);
    if (ec || !isDir) {
        repo.errors.push_back(dir.string() + ": level directory not found");
        return repo;
    }

    std::vector<std::string> jsonFileNames;
    std::filesystem::directory_iterator it(dir, ec);
    if (ec) {
        repo.errors.push_back(dir.string() + ": could not list directory");
        return repo;
    }
    for (; it != std::filesystem::directory_iterator(); it.increment(ec)) {
        if (ec) break;
        const std::filesystem::directory_entry& entry = *it;
        std::error_code fileEc;
        if (!entry.is_regular_file(fileEc) || fileEc) continue;
        if (entry.path().extension() != ".json") continue;
        jsonFileNames.push_back(entry.path().filename().string());
    }
    std::sort(jsonFileNames.begin(), jsonFileNames.end());

    std::vector<LoadedFile> loaded;
    for (const std::string& fileName : jsonFileNames) {
        std::ifstream in(dir / fileName, std::ios::binary);
        if (!in) {
            repo.errors.push_back(fileName + ": could not open file");
            continue;
        }
        std::ostringstream contents;
        contents << in.rdbuf();

        LevelLoadResult parsed = parseLevel(contents.str(), fileName);
        if (!parsed.level.has_value()) {
            repo.errors.insert(repo.errors.end(), parsed.errors.begin(), parsed.errors.end());
            continue;
        }
        loaded.push_back(LoadedFile{fileName, std::move(*parsed.level)});
    }

    std::sort(loaded.begin(), loaded.end(), [](const LoadedFile& a, const LoadedFile& b) {
        if (a.level.number != b.level.number) return a.level.number < b.level.number;
        return a.fileName < b.fileName;
    });

    for (std::size_t i = 0; i < loaded.size();) {
        std::size_t j = i + 1;
        while (j < loaded.size() && loaded[j].level.number == loaded[i].level.number) ++j;
        for (std::size_t k = i + 1; k < j; ++k) {
            repo.errors.push_back(loaded[k].fileName + ": duplicate level number " +
                                   std::to_string(loaded[i].level.number) + ", already used by " +
                                   loaded[i].fileName);
        }
        repo.levels.push_back(std::move(loaded[i].level));
        i = j;
    }

    return repo;
}

}  // namespace gridlock
