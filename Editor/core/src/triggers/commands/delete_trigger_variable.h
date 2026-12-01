#pragma once

#include <string>

namespace end_editor {

    // "triggers.variable.delete\t<name>".
    struct DeleteTriggerVariable {
        std::string name;
    };
}
