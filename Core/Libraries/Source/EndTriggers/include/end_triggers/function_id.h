#pragma once

#include <cstdint>

namespace etg {

    // An index into the function table (function_table.h). The text form stores the function's id
    // ("unit.dies"); the parser resolves it to this once.
    using FunctionId = std::uint16_t;
}
