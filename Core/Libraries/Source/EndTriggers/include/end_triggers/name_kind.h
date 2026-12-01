#pragma once

#include <cstdint>

namespace etg {

    // What a text parameter names: its argument must be a text literal, and the name must exist.
    enum class NameKind : std::uint8_t {
        none,
        area,
        unitType,
        label,
        trigger,
    };
}
