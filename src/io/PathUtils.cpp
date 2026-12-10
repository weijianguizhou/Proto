#include "io/PathUtils.h"

#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>

namespace proto {

std::filesystem::path pathFromUtf8(const std::string& text) {
    // Model files are supposed to be UTF-8, but fall back to the narrow
    // (ANSI/code-page) interpretation instead of throwing on malformed input.
#if defined(__cpp_lib_char8_t) && __cpp_lib_char8_t >= 201811L
    try {
        return std::filesystem::path(std::u8string(text.begin(), text.end()));
    } catch (const std::filesystem::filesystem_error&) {
        return std::filesystem::path(text);
    }
#else
    try {
        return std::filesystem::u8path(text);
    } catch (const std::filesystem::filesystem_error&) {
        return std::filesystem::path(text);
    }
#endif
}

std::string pathToUtf8(const std::filesystem::path& path) {
    const auto utf8 = path.u8string();
    if (utf8.empty()) {
        return {};
    }
#if defined(__cpp_lib_char8_t) && __cpp_lib_char8_t >= 201811L
    return std::string(reinterpret_cast<const char*>(utf8.data()), utf8.size());
#else
    return utf8;
#endif
}

std::string readTextFile(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return {};
    }
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

std::string envUtf8(const char* name) {
#if defined(_WIN32)
    const std::wstring wideName(name, name + std::char_traits<char>::length(name));
    if (const wchar_t* value = _wgetenv(wideName.c_str())) {
        return pathToUtf8(std::filesystem::path(value));
    }
    return {};
#else
    const char* value = std::getenv(name);
    return value != nullptr ? std::string(value) : std::string();
#endif
}

} // namespace proto
