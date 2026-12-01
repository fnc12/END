#pragma once

#include <string>

namespace end_editor {

    // "triggers.delete\t<name>".
    struct DeleteTrigger {
        std::string name;
    };
}
