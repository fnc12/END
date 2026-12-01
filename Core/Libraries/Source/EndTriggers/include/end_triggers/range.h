#pragma once

#include <cstdint>

namespace etg {

    // An inclusive range of integers.
    struct Range {
        std::int32_t minimum = 0;
        std::int32_t maximum = 0;

        constexpr bool contains(std::int32_t value) const {
            return value >= this->minimum && value <= this->maximum;
        }
    };
}
