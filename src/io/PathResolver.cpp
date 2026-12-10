#include "io/PathResolver.h"

#include <cstdlib>
#include <sstream>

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
    while (std::getline(stream, item, ':')) {
        item = trim(item);
        if (!item.empty()) {
            out.emplace_back(item);
        }
    }
}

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

    if (const char* env = std::getenv("PROTO_PACKAGE_PATHS")) {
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
            candidates.push_back(root / package / relative);
        }
    } else {
        std::filesystem::path path;
        if (cleaned.rfind("file://", 0) == 0) {
            path = cleaned.substr(std::string("file://").size());
        } else {
            path = cleaned;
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
