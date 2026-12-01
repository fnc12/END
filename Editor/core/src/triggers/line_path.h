#pragma once

#include "block_step.h"
#include "trigger_section.h"

#include <cstddef>
#include <string>
#include <vector>

namespace end_editor {

    // Where a line of a trigger is, from the trigger's root: "events/0", "conditions/1",
    // "actions/2", "actions/2/then/0", "actions/2/else/1/then/3" (END-TRIGGERS-DESIGN.md 12.2).
    // Indices count every line of the list, comments included.
    struct LinePath {
        TriggerSection triggerSection = TriggerSection::actions;
        std::size_t index = 0;
        std::vector<BlockStep> blockSteps;  // into if blocks, outermost first

        bool operator==(const LinePath&) const = default;

        // The path as text: "actions/2/then/0".
        std::string describe() const;

        // The index of the line in its own list (the last step's, else index).
        std::size_t lineIndex() const;
    };
}
