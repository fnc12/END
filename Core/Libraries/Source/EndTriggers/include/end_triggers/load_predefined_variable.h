#pragma once

#include <cstdint>

namespace etg {

    // r[target] = a predefined variable (an engine value) with the keys in r[firstKey ..
    // firstKey + keyCount).
    struct LoadPredefinedVariable {
        std::uint32_t predefinedVariableIndex = 0;
        std::uint32_t firstKeyRegister = 0;
        std::uint32_t keyCount = 0;
        std::uint32_t targetRegister = 0;

        bool operator==(const LoadPredefinedVariable&) const = default;
    };
}
