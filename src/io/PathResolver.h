#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace proto {

// Resolves mesh references found in URDF files:
//   - "package://<pkg>/<path>"  (searched against package roots and ancestors)
//   - "file://<path>"
//   - absolute and relative paths (relative to the URDF directory)
class PathResolver {
public:
    explicit PathResolver(std::filesystem::path urdfDir);

    std::optional<std::filesystem::path> resolve(const std::string& uri) const;

    void addPackageRoot(const std::filesystem::path& root);

private:
    std::filesystem::path urdfDir_;
    std::vector<std::filesystem::path> packageRoots_;
};

} // namespace proto
