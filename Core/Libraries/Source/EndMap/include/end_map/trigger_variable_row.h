#pragma once

// trigger_variables: the user variables in order: name, type and initial value as text (the
// EndTriggers text form, END-TRIGGERS-DESIGN.md 6). What exactly goes into the text columns is
// settled with the editor's trigger tables (phase 3).

#include <cstdint>
#include <string>

namespace end_map {

    struct TriggerVariableRow {
        std::int64_t position = 0;

        std::string name;

        std::string type;

        std::string initialValue;

        bool operator==(const TriggerVariableRow&) const = default;
    };
}
