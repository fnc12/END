#pragma once

#include "model/map_slot_rules_data.h"
#include "storage.h"

#include <vector>

namespace end_editor::client {

    // The open map's name in the game's map list, its WorldInfo values and its map.str entries (map_properties,
    // map_world_info, map_strings) and its slot rules: what the Map Properties dialog shows.
    struct MapPropertiesData {
        MapPropertiesRow mapPropertiesRow;
        std::vector<MapWorldInfoRow> worldInfo;
        std::vector<MapStringEntryRow> strings;
        MapSlotRulesData slotRules;
    };
}
