#pragma once

#include <string>
#include "../line_path.h"
#include "../trigger_line.h"

namespace end_editor {

    // "triggers.line.set\t<name>\t<path>\t<line>": the line replaced; an if keeps its blocks when
    // the new line is an if.
    struct SetTriggerLine {
        std::string name;
        LinePath linePath;
        TriggerLine triggerLine;
    };
}
