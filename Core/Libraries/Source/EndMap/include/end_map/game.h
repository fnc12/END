#pragma once

// The game data a map is for (END-TRIGGERS-DESIGN.md 11.2), as map_info.game stores it.

#include <cstdint>

namespace end_map {

    enum class Game : std::int32_t {
        zeroHour = 1,
        generals = 2,
    };
}
