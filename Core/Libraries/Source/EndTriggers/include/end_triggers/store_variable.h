#pragma once

#include <cstdint>

namespace etg {

    // A user variable = r[source].
    struct StoreVariable {
        std::uint32_t variableIndex = 0;
        std::uint32_t sourceRegister = 0;

        bool operator==(const StoreVariable&) const = default;
    };
}
