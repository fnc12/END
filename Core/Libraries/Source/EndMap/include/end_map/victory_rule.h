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

// Who decides victory and defeat on a map (its map rule victory, MapRuleNames): the engine (no rule, or
// victory = engine: a player with nothing left is defeated, as always) or the map's triggers (victory = triggers:
// only the triggers' player.defeat, a surrender or a player who left; VictoryConditions in the game).

#include "map_rule_row.h"

#include <span>

namespace end_map {

    class VictoryRule {
      public:
        // Whether the map rules give the victory to the map's triggers (victory = triggers).
        bool isByTriggers(std::span<const MapRuleRow> mapRules) const;
    };
}
