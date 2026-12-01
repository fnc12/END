#pragma once

#include <cstdint>

namespace etg {

    // An integer written in the text: 5, -2147483648.
    struct IntegerLiteral {
        std::int32_t value = 0;

        bool operator==(const IntegerLiteral&) const = default;
    };
}
