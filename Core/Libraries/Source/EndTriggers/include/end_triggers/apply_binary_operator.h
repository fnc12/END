#pragma once

#include "binary_operator.h"

#include <cstdint>

namespace etg {

    // r[target] = r[left] op r[right]: arithmetic (the trap and wrap rules of arithmetic.h) or a
    // comparison. and/or are never applied: they compile to jumps (short-circuit).
    struct ApplyBinaryOperator {
        BinaryOperator binaryOperator = BinaryOperator::add;
        std::uint32_t leftRegister = 0;
        std::uint32_t rightRegister = 0;
        std::uint32_t targetRegister = 0;

        bool operator==(const ApplyBinaryOperator&) const = default;
    };
}
