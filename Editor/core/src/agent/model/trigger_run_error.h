#pragma once

#include <cstdint>
#include <string>

namespace end_editor::agent {

    // An END trigger runtime error of the last test play (map_trigger_run_errors): the trigger the
    // game named ("" for a start value), what it is about, the line's path and where it is in the
    // trigger's text, the frame, the kind and the message.
    struct TriggerRunError {
        std::string trigger;
        std::string subject;
        std::string linePath;
        int line = 0;
        int column = 0;
        int length = 0;
        std::int64_t frame = 0;
        std::string kind;
        std::string message;

        bool operator==(const TriggerRunError&) const = default;
    };
}
