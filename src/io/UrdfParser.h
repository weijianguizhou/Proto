#pragma once

#include "io/ParseResult.h"

#include <filesystem>

namespace proto {

ParseResult parseUrdf(const std::filesystem::path& path);

} // namespace proto
