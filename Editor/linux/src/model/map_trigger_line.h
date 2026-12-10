#pragma once

#include "storage.h"

#include <vector>

namespace end_editor::client {

    // A line of an END trigger as the Triggers pane shows it (map_trigger_lines): a section or branch header, or an
    // event, condition or action with its parts (map_trigger_parts: plain text, or an argument with its path).
    struct MapTriggerLine {
        MapTriggerLineRow mapTriggerLineRow;
        std::vector<MapTriggerPartRow> parts;

        // A header ("section", "then", "else"): a title with a "+", not a line of its own.
        bool isHeader() const;
    };
}
