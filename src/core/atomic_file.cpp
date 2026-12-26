#include "core/atomic_file.hpp"

#include <fstream>
#include <sstream>
#include <system_error>

namespace gridlock {

std::optional<std::string> readRegularFile(const std::filesystem::path& path) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) return std::nullopt;
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) return std::nullopt;
    std::ostringstream buf;
    buf << in.rdbuf();
    return buf.str();
}

bool writeAtomic(const std::filesystem::path& path, const std::string& content, std::string& error) {
    error.clear();
    std::error_code ec;
    const std::filesystem::path dir = path.parent_path();
    if (!dir.empty()) {
        std::filesystem::create_directories(dir, ec);
        if (ec && !std::filesystem::is_directory(dir)) {
            error = "could not create " + dir.string() + ": " + ec.message();
            return false;
        }
    }

    std::filesystem::path temp = path;
    temp += ".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) {
            error = "could not open " + temp.string() + " for writing";
            return false;
        }
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
        out.flush();
        if (!out) {
            error = "could not write " + temp.string();
            std::error_code removeEc;
            std::filesystem::remove(temp, removeEc);
            return false;
        }
    }

    std::filesystem::rename(temp, path, ec);
    if (ec) {
        error = "could not replace " + path.string() + ": " + ec.message();
        std::error_code removeEc;
        std::filesystem::remove(temp, removeEc);
        return false;
    }
    return true;
}

}  // namespace gridlock
