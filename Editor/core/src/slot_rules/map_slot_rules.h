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

#include <vector>

namespace end_editor {

    // A map's slot rules as the editor keeps them (LayerFiles): the rows of the END map's map_slots, positions 0..
    // in order, and of its map_rules, names in increasing order. None: the map plays as a map without them.
    struct MapSlotRules {
        std::vector<end_map::MapSlotRow> mapSlots;
        std::vector<end_map::MapRuleRow> mapRules;

        bool operator==(const MapSlotRules&) const = default;
    };
}
