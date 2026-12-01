#pragma once

#include <cstdint>

namespace end_editor {

    // The two action lists of an if block: "then" and "else" in a path.
    enum class IfBranch : std::uint8_t {
        thenActions,
        elseActions,
    };
}
