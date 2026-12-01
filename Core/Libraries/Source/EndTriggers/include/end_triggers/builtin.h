#pragma once

#include <cstdint>

namespace etg {

    // Functions whose value the checker can fold from constant arguments (the VM computes them the
    // same way): min, max, clamp.
    enum class Builtin : std::uint8_t {
        none,
        minimum,
        maximum,
        clamp,
    };
}
