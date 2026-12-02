#pragma once

#include <cstdint>

namespace etg {

    // r[target] = value: an integer, a boolean (0/1) or a text (an index into the text constants).
    struct LoadInteger {
        std::int32_t value = 0;
        std::uint32_t targetRegister = 0;

        bool operator==(const LoadInteger&) const = default;
    };
}
