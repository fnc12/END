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

// Whether a map's players have the general's powers (its map rule general_powers, MapRuleNames): on (no rule, or
// general_powers = on: general's points from the ranks, the general's powers to buy with them, as always) or off
// (general_powers = off: no general's points, so nothing to buy, for a human or a computer player, while the general's
// level still rises with his experience; GameLogic and Player in the game).

#include "map_rule_row.h"

#include <span>

namespace end_map {

    class GeneralPowersRule {
      public:
        // Whether the map rules take the general's powers away (general_powers = off).
        bool areOff(std::span<const MapRuleRow> mapRules) const;
    };
}
