/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#pragma once

#include "end_map/map_rule_row.h"
#include "end_map/map_slot_row.h"

#include <string>
#include <vector>

namespace end_editor::client {

    // The open map's slot rules (map_slot_rules, map_rules, map_slot_rules_check): what the Map Properties dialog's
    // Slots section shows.
    struct MapSlotRulesData {
        std::vector<end_map::MapSlotRow> mapSlots;
        // map_rules' victory: no row is victory by the engine.
        std::string victory = "engine";
        // map_rules' general_powers: no row is the general's powers as always.
        std::string generalPowers = "on";
        // map_rules' radar: no row is the radar as always.
        std::string radar = "normal";
        // Why the game cannot play the rules, "" when it can.
        std::string problem;

        bool operator==(const MapSlotRulesData&) const = default;
    };
}
