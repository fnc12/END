#pragma once

#include <cstdint>

namespace etg {

    // A predefined variable with the keys in r[firstKey .. firstKey + keyCount) = r[source]; a value
    // outside the variable's range is a runtime error.
    struct StorePredefinedVariable {
        std::uint32_t predefinedVariableIndex = 0;
        std::uint32_t firstKeyRegister = 0;
        std::uint32_t keyCount = 0;
        std::uint32_t sourceRegister = 0;

        bool operator==(const StorePredefinedVariable&) const = default;
    };
}
