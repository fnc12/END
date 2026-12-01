#pragma once

#include "if_branch.h"

#include <cstddef>

namespace end_editor {

    // One step into an if block of a line path: its then or else list, and the line there.
    struct BlockStep {
        IfBranch ifBranch = IfBranch::thenActions;
        std::size_t index = 0;

        bool operator==(const BlockStep&) const = default;
    };
}
