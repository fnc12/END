#pragma once

#include <string>
#include "../line_path.h"
#include "../trigger_line.h"

namespace end_editor {

    // "triggers.line.add\t<name>\t<path>\t<line>": a new line at the path (before the line there,
    // or at the end of its list). The line is its text form, parsed for the path's section: a call,
    // a condition, "set X = e", "if <condition>" (an empty if block), or "// text".
    struct AddTriggerLine {
        std::string name;
        LinePath linePath;
        TriggerLine triggerLine;
    };
}
