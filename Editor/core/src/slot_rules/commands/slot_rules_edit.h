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

// The commands of a map's slot rules, "map.slots.*" and "map.rules.*", as typed values: read once at the C ABI
// boundary (SlotRulesCommandParser), run by SlotRulesEditor. Each edit is one undo step of the map's history.

#include "add_map_slot.h"
#include "apply_slot_template.h"
#include "clear_map_slots.h"
#include "delete_map_slot.h"
#include "set_map_rule.h"
#include "set_map_slot.h"

#include <variant>

namespace end_editor {

    using SlotRulesEdit =
        std::variant<AddMapSlot, DeleteMapSlot, SetMapSlot, ClearMapSlots, ApplySlotTemplate, SetMapRule>;
}
