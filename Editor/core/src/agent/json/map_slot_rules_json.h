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

#include "agent/json/json.h"
#include "agent/model/map_rule.h"
#include "agent/model/map_slot.h"
#include "agent/model/map_slot_rules.h"

// GET /map/slots.
namespace end_editor::agent {

    void to_json(Json& json, const MapSlot& mapSlot);

    void from_json(const Json& json, MapSlot& mapSlot);

    void to_json(Json& json, const MapRule& mapRule);

    void from_json(const Json& json, MapRule& mapRule);

    void to_json(Json& json, const MapSlotRules& mapSlotRules);

    void from_json(const Json& json, MapSlotRules& mapSlotRules);
}
