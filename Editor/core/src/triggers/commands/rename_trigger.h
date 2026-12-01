#pragma once

#include <string>

namespace end_editor {

    // "triggers.rename\t<name>\t<new name>": trigger("<name>") arguments are renamed too.
    struct RenameTrigger {
        std::string name;
        std::string newName;
    };
}
