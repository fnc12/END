#pragma once

#include "game.h"

#include <cstdint>

namespace etg {

    // The games an entry of the function table exists for: one bit per Game.
    enum class GameSet : std::uint8_t {
        zeroHour = 1,
        generals = 2,
        both = 3,
    };

    // Whether the game is in the set.
    constexpr bool contains(GameSet gameSet, Game game) {
        return (static_cast<std::uint8_t>(gameSet) & (1u << static_cast<std::uint8_t>(game))) != 0;
    }
}
