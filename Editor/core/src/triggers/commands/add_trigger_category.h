#pragma once

#include <string>

namespace end_editor {

    // "triggers.category.add\t<name>": a new category at the end.
    struct AddTriggerCategory {
        std::string name;
    };
}
