#pragma once

#include <cstddef>
#include <string>

namespace end_editor {

    // "triggers.move\t<name>\t<category>\t<index>": into the category ("" none), at the index among
    // its triggers (counted without the trigger itself); an index past the end is the end.
    struct MoveTrigger {
        std::string name;
        std::string categoryName;
        std::size_t index = 0;
    };
}
