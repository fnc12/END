#pragma once

#include <string>
#include <vector>

namespace end_editor {

    // "triggers.comment\t<name>\t<text>": the trigger's comment, one comment line per line of the
    // text ("" none).
    struct SetTriggerComment {
        std::string name;
        std::vector<std::string> lines;
    };
}
