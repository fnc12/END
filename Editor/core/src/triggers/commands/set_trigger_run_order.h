#pragma once

#include <cstddef>
#include <string>

namespace end_editor {

    // "triggers.run_order\t<name>\t<position>": the trigger moved to that place in the run order (0 the
    // first; a position past the end is the last). The run order is one list for the whole map, the
    // order the game runs triggers in (END-TRIGGERS-DESIGN.md 9.6); categories do not change it, so the
    // trigger may move past triggers of other categories and stays in its own.
    struct SetTriggerRunOrder {
        std::string name;
        std::size_t position = 0;
    };
}
