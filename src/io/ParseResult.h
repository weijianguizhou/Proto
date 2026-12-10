#pragma once

#include "core/Model.h"

#include <string>

namespace proto {

struct ParseResult {
    Model model;
    bool ok{false};
    std::string error;
};

} // namespace proto
