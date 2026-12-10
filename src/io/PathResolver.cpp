#include "io/PathResolver.h"

#include "io/PathUtils.h"

#include <cstdlib>
#include <sstream>

#if defined(_WIN32)
#define PROTO_PATH_LIST_SEPARATOR ';'
#else
#define PROTO_PATH_LIST_SEPARATOR ':'
#endif

namespace proto {
namespace {

std::string trim(const std::string& value) {
    const auto begin = value.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) {
        return {};
    }
    const auto end = value.find_last_not_of(" \t\r\n");
    return value.substr(begin, end - begin + 1);
}

void splitPaths(const std::string& value, std::vector<std::filesystem::path>& out) {
    std::stringstream stream(value);
    std::string item;
    while (std::getline(stream, item, PROTO_PATH_LIST_SEPARATOR)) {
        item = trim(item);
        if (!item.empty()) {
            out.push_back(pathFromUtf8(item));
        }
    }
}

// Convert %20-style escapes used by file:// URIs.
std::string decodePercentEscapes(const std::string& value) {
    std::string decoded;
    decoded.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '%' && i + 2 < value.size()) {
            const auto hexValue = [](char c) -> int {
                if (c >= '0' && c <= '9') {
                    return c - '0';
                }
                if (c >= 'a' && c <= 'f') {
                    return c - 'a' + 10;
                }
                if (c >= 'A' && c <= 'F') {
                    return c - 'A' + 10;
                }
                return -1;
            };
            const int high = hexValue(value[i + 1]);
            const int low = hexValue(value[i + 2]);
            if (high >= 0 && low >= 0) {
                decoded.push_back(static_cast<char>((high << 4) | low));
                i += 2;
                continue;
            }
        }
        decoded.push_back(value[i]);
    }
    return decoded;
}

#if defined(_WIN32)
// "file:///C:/model/foo.obj" becomes "/C:/model/foo.obj" after stripping the
// scheme; Windows expects "C:/model/foo.obj".
std::string stripWindowsDriveSlash(const std::string& path) {
    if (path.size() >= 3 && path[0] == '/' && path[1] != '/' &&
        ((path[1] >= 'A' && path[1] <= 'Z') || (path[1] >= 'a' && path[1] <= 'z')) &&
        path[2] == ':') {
        return path.substr(1);
    }
    return path;
}
#endif

} // namespace

PathResolver::PathResolver(std::filesystem::path urdfDir) : urdfDir_(std::move(urdfDir)) {
    // "package://" is common in ROS descriptions. Without a ROS installation we
    // approximate it by looking for a sibling directory named after the package
    // in every ancestor of the URDF directory.
    std::filesystem::path dir = std::filesystem::absolute(urdfDir_);
    while (!dir.empty()) {
        packageRoots_.push_back(dir);
        if (dir == dir.root_path()) {
            break;
        }
        dir = dir.parent_path();
    }

    if (const std::string env = envUtf8("PROTO_PACKAGE_PATHS"); !env.empty()) {
        splitPaths(env, packageRoots_);
    }
}

void PathResolver::addPackageRoot(const std::filesystem::path& root) { packageRoots_.push_back(root); }

std::optional<std::filesystem::path> PathResolver::resolve(const std::string& uri) const {
    const std::string cleaned = trim(uri);
    if (cleaned.empty()) {
        return std::nullopt;
    }

    std::vector<std::filesystem::path> candidates;

    if (cleaned.rfind("package://", 0) == 0) {
        const std::string rest = cleaned.substr(std::string("package://").size());
        const auto slash = rest.find('/');
        if (slash == std::string::npos) {
            return std::nullopt;
        }
        const std::string package = rest.substr(0, slash);
        const std::string relative = rest.substr(slash + 1);
        for (const auto& root : packageRoots_) {
            candidates.push_back(root / pathFromUtf8(package) / pathFromUtf8(relative));
        }
    } else {
        std::filesystem::path path;
        if (cleaned.rfind("file://", 0) == 0) {
            std::string local = decodePercentEscapes(cleaned.substr(std::string("file://").size()));
#if defined(_WIN32)
            local = stripWindowsDriveSlash(local);
#endif
            path = pathFromUtf8(local);
        } else {
            path = pathFromUtf8(cleaned);
        }
        if (path.is_absolute()) {
            candidates.push_back(path);
        } else {
            candidates.push_back(urdfDir_ / path);
        }
    }

    std::error_code error;
    for (const auto& candidate : candidates) {
        if (std::filesystem::is_regular_file(candidate, error)) {
            return std::filesystem::absolute(candidate);
        }
        error.clear();
    }
    return std::nullopt;
}

} // namespace proto
