#pragma once

// The table "trigger_variables": An END trigger variable got a new value (every variable at the start).

#include <cstdint>
#include <string>

namespace replay_trace {

    struct TriggerVariableRow {
        std::int64_t sequence = 0;

        std::int64_t frame = 0;

        std::string variable;

        std::int64_t value = 0;

        bool operator==(const TriggerVariableRow&) const = default;
    };
}
