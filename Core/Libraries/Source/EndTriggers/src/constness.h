#pragma once

#include <algorithm>
#include <cstdint>

namespace etg {

    // What is known of an expression before the game runs, weakest first: nothing (a run-time
    // value), constant (known at load: object_type("X"), start_player(1), a text) or folded (an
    // integer or boolean computed by the checker).
    enum class Constness : std::uint8_t {
        none,
        constant,
        folded,
    };

    constexpr Constness weakest(Constness leftConstness, Constness rightConstness) {
        return std::min(leftConstness, rightConstness);
    }
}
