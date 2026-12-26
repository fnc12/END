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

#include <optional>
#include <string_view>

namespace end_editor {

    // The names of the map_slots columns map.slots.set takes: those of the END map's table ("controller_locked").
    class MapSlotColumnNames {
      public:
        std::string_view name(MapSlotColumn mapSlotColumn) const;

        // None for a name that is not one of them.
        std::optional<MapSlotColumn> column(std::string_view name) const;
    };
}
