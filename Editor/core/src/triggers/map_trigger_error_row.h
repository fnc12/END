#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // map_trigger_errors: A checker error of the trigger set (type errors are compile errors, END-TRIGGERS-DESIGN.md 5.4):
    // in a trigger (`trigger_id`, the line's `line_path`, "" the trigger itself; `line`, `column`,
    // `length` in the trigger's text), or in a variable or initial value (trigger_id 0, `subject`
    // its name).
    struct MapTriggerErrorRow {
        std::int64_t id = 0;
        std::int64_t triggerId = 0;
        std::string subject;
        std::string linePath;
        int line = 0;
        int column = 0;
        int length = 0;
        std::string message;
    };
}
