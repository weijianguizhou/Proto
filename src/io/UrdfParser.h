#pragma once

#include "core/Model.h"

#include <filesystem>
#include <string>

namespace proto {

struct UrdfParseResult {
    Model model;
    bool ok{false};
    std::string error;
};

UrdfParseResult parseUrdf(const std::filesystem::path& path);

} // namespace proto
