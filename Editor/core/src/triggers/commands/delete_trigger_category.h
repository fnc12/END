#pragma once

#include <string>

namespace end_editor {

    // "triggers.category.delete\t<name>": refused while triggers are in it.
    struct DeleteTriggerCategory {
        std::string name;
    };
}
