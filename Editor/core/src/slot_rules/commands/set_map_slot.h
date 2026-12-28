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

#include "slot_rules/map_slot_column.h"

#include <cstdint>
#include <string>

namespace end_editor {

    // "map.slots.set\t<position>\t<column>\t<value>": one column of a slot (MapSlotColumnNames). A flag is 1 or 0;
    // controller, difficulty and starting_objects are one of their values; a list (factions, start_positions,
    // teams) and starting_money are any text, the slot rules' check says what is wrong with them.
    struct SetMapSlot {
        std::int64_t position = 0;
        MapSlotColumn mapSlotColumn = MapSlotColumn::controller;
        std::string value;

        bool operator==(const SetMapSlot&) const = default;
    };
}
