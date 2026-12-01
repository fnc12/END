#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // map_trigger_apply: The answer to the last text view Apply (triggers.set_text): `serial` grows with each; `ok`, or
    // the parse error's message and where it is in the text (1-based line and column).
    struct MapTriggerApplyRow {
        std::int64_t id = 1;
        std::int64_t serial = 0;
        std::string triggerName;
        bool ok = true;
        int line = 0;
        int column = 0;
        int length = 0;
        std::string message;
    };
}
