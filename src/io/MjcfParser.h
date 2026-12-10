#pragma once

#include "io/ParseResult.h"

#include <filesystem>

namespace proto {

ParseResult parseMjcf(const std::filesystem::path& path);

} // namespace proto
