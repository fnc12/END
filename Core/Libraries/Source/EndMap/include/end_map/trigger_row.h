#pragma once

// triggers: the triggers in order: name, category ("" none), the WC3 flags and the trigger's
// canonical text (the EndTriggers text form, END-TRIGGERS-DESIGN.md 6).

#include <cstdint>
#include <string>

namespace end_map {

    struct TriggerRow {
        std::int64_t position = 0;

        std::string name;

        std::string category;

        bool enabled = true;

        bool initiallyOn = true;

        std::string text;

        bool operator==(const TriggerRow&) const = default;
    };
}
