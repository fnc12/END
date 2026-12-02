#pragma once

#include <cstdint>

namespace etg {

    // r[target] = the value of a user variable.
    struct LoadVariable {
        std::uint32_t variableIndex = 0;
        std::uint32_t targetRegister = 0;

        bool operator==(const LoadVariable&) const = default;
    };
}
