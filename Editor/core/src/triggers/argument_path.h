#pragma once

#include "argument_step.h"
#include "line_path.h"

#include <string>
#include <vector>

namespace end_editor {

    // Where an argument (any expression inside a line) is: the line, then the steps down to it:
    // "actions/0/argument/1", "actions/1/value/left", "conditions/0/condition/argument/1",
    // "actions/2/condition/right".
    struct ArgumentPath {
        LinePath linePath;
        std::vector<ArgumentStep> argumentSteps;  // at least one

        bool operator==(const ArgumentPath&) const = default;

        std::string describe() const;
    };
}
