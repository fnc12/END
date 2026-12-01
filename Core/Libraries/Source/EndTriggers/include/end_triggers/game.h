#pragma once

#include <cstdint>

namespace etg {

    // The game data a map is for (END-TRIGGERS-DESIGN.md 11.2).
    enum class Game : std::uint8_t {
        zeroHour,
        generals,
    };
}
