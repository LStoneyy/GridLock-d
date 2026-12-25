#include "game/paths.hpp"

#include <cstdlib>
#include <system_error>

namespace gridlock {

std::filesystem::path executableDir() {
    std::error_code ec;
    const std::filesystem::path exe = std::filesystem::read_symlink("/proc/self/exe", ec);
    if (ec) {
        return std::filesystem::current_path();
    }
    return exe.parent_path();
}

std::filesystem::path resolveDataDir() {
    if (const char* env = std::getenv("GRIDLOCKD_DATA_DIR"); env != nullptr && *env != '\0') {
        return std::filesystem::path(env);
    }

    const std::filesystem::path exeDir = executableDir();
    const std::filesystem::path besideExe = exeDir / "data";

    std::error_code ec;
    if (std::filesystem::is_directory(besideExe, ec)) {
        return besideExe;
    }

    const std::filesystem::path installed = exeDir / ".." / "share" / "gridlockd";
    if (std::filesystem::is_directory(installed, ec)) {
        return installed;
    }

    return besideExe;
}

}  // namespace gridlock
