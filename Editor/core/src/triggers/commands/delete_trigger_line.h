#pragma once

#include <string>
#include "../line_path.h"

namespace end_editor {

    // "triggers.line.delete\t<name>\t<path>": an if with its blocks.
    struct DeleteTriggerLine {
        std::string name;
        LinePath linePath;
    };
}
