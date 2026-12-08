#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // map_triggers: A trigger of the open map, in the set's order. `text` is its canonical text (the text view, the map
    // file's row); `comment` its comment lines joined by line breaks. `failed`: the last test play reported a runtime
    // error of it (map_trigger_run_errors). Never purple: purple is what differs from the game's original, and the
    // game has no END triggers to compare with (END-TRIGGERS-DESIGN.md 12.1).
    struct MapTriggerRow {
        std::int64_t id = 0;
        int position = 0;
        std::string name;
        std::string category;
        bool enabled = true;
        bool initiallyOn = true;
        std::string comment;
        std::string text;
        int errorCount = 0;
        bool failed = false;
        bool purple = false;
        int eventCount = 0;
        int conditionCount = 0;
        int actionCount = 0;
    };
}
