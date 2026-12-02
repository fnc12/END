#pragma once

#include <cstdint>

namespace etg {

    // An index into the function table (function_table.h). The text form stores the function's id
    // ("object.did_die"); the parser resolves it to this once.
    using FunctionId = std::uint16_t;
}
