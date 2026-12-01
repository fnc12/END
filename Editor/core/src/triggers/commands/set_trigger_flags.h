#pragma once

#include <string>

namespace end_editor {

    // "triggers.flags\t<name>\t<enabled 0|1>\t<initially on 0|1>": WC3's Enabled and Initially on.
    struct SetTriggerFlags {
        std::string name;
        bool enabled = true;
        bool initiallyOn = true;
    };
}
