#pragma once

#include <cstdint>

namespace etg {

    // Go on at the target instruction when r[condition] is not 0.
    struct JumpIfTrue {
        std::uint32_t conditionRegister = 0;
        std::uint32_t targetInstruction = 0;

        bool operator==(const JumpIfTrue&) const = default;
    };
}
