#pragma once

#include <string>
#include "../line_path.h"

namespace end_editor {

    // "triggers.line.move\t<name>\t<from path>\t<to path>": a drag. `to` is where it goes in the
    // trigger as it is before the move (before the line there, or at the end of that list); only
    // into a section of its kind, never into itself.
    struct MoveTriggerLine {
        std::string name;
        LinePath fromLinePath;
        LinePath toLinePath;
    };
}
