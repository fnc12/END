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

// Whether a map's players have the radar from the start (its map rule radar, MapRuleNames): normal (no rule, or radar =
// normal: a player has the radar with a building or a unit that gives it, as always) or on (radar = on: every player,
// human or computer, has it from the first frame to the end, as EA's script action RADAR_FORCE_ENABLE gives it;
// GameLogic in the game).

#include "map_rule_row.h"

#include <span>

namespace end_map {

    class RadarRule {
      public:
        // Whether the map rules give every player the radar (radar = on).
        bool isOn(std::span<const MapRuleRow> mapRules) const;
    };
}
