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

#include "slot_rules/map_slot_rules.h"

namespace end_editor {

    // The templates of slot rules map.slots.template puts in place of a map's.
    class SlotRulesTemplate {
      public:
        // Armies on triggers and one human, on a map with two start positions: slot 0 a human (the lobbies seat the
        // host there) with the faction the map gives him, no start position (his camera starts at his ally's) and
        // either team; slots 1 and 2 computer players the map's triggers drive, at either start position, one per
        // team, of USA, China or GLA; no starting objects (the map places the bases); victory by the triggers.
        MapSlotRules triggerArmies() const;
    };
}
