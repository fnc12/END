#pragma once

#include <cstdint>

namespace etg {

    // Go on at the target instruction.
    struct Jump {
        std::uint32_t targetInstruction = 0;

        bool operator==(const Jump&) const = default;
    };
}
