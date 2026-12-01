#pragma once

#include <string>

namespace end_editor {

    // "triggers.add\t<category>\t<name>": a new trigger with empty blocks at the end of the category
    // ("" none).
    struct AddTrigger {
        std::string categoryName;
        std::string name;
    };
}
