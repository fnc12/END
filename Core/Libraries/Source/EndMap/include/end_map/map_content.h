#pragma once

// Everything an END map file holds, as values: one member per table (END-TRIGGERS-DESIGN.md 7.2).
// Each list is in primary key order (positions and names strictly increasing); ContentChecker says
// what a valid content is. EndMapWriter writes it, EndMapReader gives it back, ContentDigester
// computes its identity.

#include "map_chunks_row.h"
#include "map_file_row.h"
#include "map_info_row.h"
#include "map_ini_row.h"
#include "map_rule_row.h"
#include "map_slot_row.h"
#include "map_string_row.h"
#include "predefined_initial_row.h"
#include "trigger_category_row.h"
#include "trigger_row.h"
#include "trigger_variable_row.h"

#include <vector>

namespace end_map {

    struct MapContent {
        MapInfoRow mapInfo;

        MapChunksRow mapChunks;

        std::vector<MapIniRow> mapIni;

        std::vector<MapStringRow> mapStrings;

        std::vector<MapFileRow> mapFiles;

        std::vector<TriggerCategoryRow> triggerCategories;

        std::vector<TriggerVariableRow> triggerVariables;

        std::vector<TriggerRow> triggers;

        std::vector<PredefinedInitialRow> predefinedInitials;

        // Format version 3 and above (FormatVersionRule::slotRulesVersion): a map of before has neither.
        std::vector<MapSlotRow> mapSlots;

        std::vector<MapRuleRow> mapRules;

        bool operator==(const MapContent&) const = default;
    };
}
