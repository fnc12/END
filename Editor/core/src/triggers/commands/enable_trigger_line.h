#pragma once

#include <string>
#include "../line_path.h"

namespace end_editor {

    // "triggers.line.enable\t<name>\t<path>\t<0|1>": a line is turned off by commenting it out
    // (END-TRIGGERS-DESIGN.md 6.5) and on again by reading the comment back as a line.
    struct EnableTriggerLine {
        std::string name;
        LinePath linePath;
        bool enabled = true;
    };
}
