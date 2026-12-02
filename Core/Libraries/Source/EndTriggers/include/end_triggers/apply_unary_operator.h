#pragma once

#include "unary_operator.h"

#include <cstdint>

namespace etg {

    // r[target] = -r[source] (traps on INT32_MIN) or not r[source].
    struct ApplyUnaryOperator {
        UnaryOperator unaryOperator = UnaryOperator::negate;
        std::uint32_t sourceRegister = 0;
        std::uint32_t targetRegister = 0;

        bool operator==(const ApplyUnaryOperator&) const = default;
    };
}
