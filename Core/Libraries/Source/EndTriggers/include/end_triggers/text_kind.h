#pragma once

#include <cstdint>

namespace etg {

    // What a text constant is: the text itself ("Crisis") or a string label (label("MAP:Crisis")),
    // which the engine looks up in the map's and the game's strings.
    enum class TextKind : std::uint8_t {
        plain,
        label,
    };
}
