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

#include <cstdint>
#include <string>

namespace end_editor {

    // The open map's slot rules checked (SlotRulesCheck): one row, written with map_slot_rules and map_rules.
    struct MapSlotRulesCheckRow {
        std::int64_t id = 1;
        // Why the game cannot play the rules (what Save refuses them with), "" when it can or the map has none.
        std::string problem;
    };
}
