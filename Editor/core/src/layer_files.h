#pragma once

#include "ini_text.h"
#include "map_strings.h"
#include "slot_rules/map_slot_rules.h"

namespace end_editor {

    // A map's own files as the editor keeps them (map_layer.h): its map.ini line for line and its
    // map.str entry for entry. What an undo step of the map's objects goes back to (map_document.h):
    // the exact text both files had.
    struct LayerFiles {
        ini::Document ini;
        MapStrings strings;
        // The END trigger set's canonical text (MapTriggers; END-TRIGGERS-DESIGN.md 12.3): an undo
        // step of a trigger edit goes back to the exact text.
        std::string triggers;
        // The map's slot rules (map_slots and map_rules of the END map): an undo step of an edit of them goes back
        // to the rows as they were.
        MapSlotRules mapSlotRules;
        bool operator==(const LayerFiles&) const = default;
    };
}
