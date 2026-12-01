#pragma once

#include <string>

namespace end_editor {

    // "triggers.category.rename\t<name>\t<new name>": its triggers move with it.
    struct RenameTriggerCategory {
        std::string name;
        std::string newName;
    };
}
