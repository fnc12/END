#pragma once

#include <string>

namespace end_editor {

    // "triggers.add\t<category>\t<name>": a new trigger with empty blocks in the category ("" none),
    // last in the run order (so last in its category too).
    struct AddTrigger {
        std::string categoryName;
        std::string name;
    };
}
