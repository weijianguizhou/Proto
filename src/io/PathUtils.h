#pragma once

#include <filesystem>
#include <string>

namespace proto {

// Project files (URDF/MJCF) and the Qt layer exchange paths as UTF-8 strings.
// std::filesystem::path on Windows stores UTF-16, so narrow strings must not be
// passed through the native code page. These helpers perform the conversion
// explicitly and keep non-ASCII paths (e.g. Chinese user names/directories)
// working on Windows.
std::filesystem::path pathFromUtf8(const std::string& text);
std::string pathToUtf8(const std::filesystem::path& path);

// Read a whole text file through std::filesystem so that Windows wide paths
// are honoured. Returns an empty string when the file cannot be opened.
std::string readTextFile(const std::filesystem::path& path);

// Read an environment variable as UTF-8. On Windows std::getenv() returns the
// ANSI code page (and loses non-ASCII characters), so the wide variant is used.
std::string envUtf8(const char* name);

} // namespace proto
