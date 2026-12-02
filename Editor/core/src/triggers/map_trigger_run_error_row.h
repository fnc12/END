#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // map_trigger_run_errors: An END trigger runtime error of the last test play (END-TRIGGERS-DESIGN.md
    // 10.3), as the game wrote it into play.log, in its order: the trigger it names (`trigger_name`,
    // "" for a start value) and, when the open map has it, its row (`trigger_id`) and the line row at
    // its `line_path` (`line_id`; 0 when the trigger or the line is not there, e.g. edited away
    // since); `subject` what it is about (the trigger, or the variable or predefined start value of
    // a start value error); `line`, `column`, `length` in the trigger's text, the frame, the kind
    // (overflow, division_by_zero, ...) and the message.
    struct MapTriggerRunErrorRow {
        std::int64_t id = 0;
        std::int64_t triggerId = 0;
        std::int64_t lineId = 0;
        std::string triggerName;
        std::string subject;
        std::string linePath;
        int line = 0;
        int column = 0;
        int length = 0;
        std::int64_t frame = 0;
        std::string kind;
        std::string message;
    };
}
