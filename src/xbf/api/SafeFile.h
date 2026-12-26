#pragma once

#include <filesystem>
#include <fstream>
#include <string>

namespace xbf {

// Replaces the file only when all of the text has been written (a full disk): otherwise the old one stays as it was.
inline bool replaceFile(std::filesystem::path const& path, std::string const& text) {
    auto written = path;
    written += ".tmp";
    std::ofstream file(written, std::ios::binary | std::ios::trunc);
    file << text;
    file.close(); // sets the failbit when the rest could not be written

    std::error_code error;
    if (file) std::filesystem::rename(written, path, error);
    if (file && !error) return true;
    std::filesystem::remove(written, error);
    return false;
}

} // namespace xbf
