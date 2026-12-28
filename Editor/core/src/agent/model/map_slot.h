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

namespace end_editor::agent {

    // A slot rule of the open map (map_slot_rules: the END map's map_slots), GET /map/slots. The values are those
    // map.slots.set takes: controller human, computer, map or any; difficulty easy, medium, hard or "" (the
    // lobby's); start_positions and teams lists of numbers separated by ';' ("" any, start_positions "none" no
    // start position); factions PlayerTemplate names separated by ';' ("" the lobby's list); starting_objects
    // faction or none; starting_money a number from 0 ("" the lobby's money).
    struct MapSlot {
        std::int64_t position = 0;
        std::string controller;
        bool controllerLocked = false;
        std::string factions;
        bool factionHidden = false;
        std::string difficulty;
        bool difficultyLocked = false;
        std::string startPositions;
        std::string teams;
        std::string startingObjects;
        std::string startingMoney;

        bool operator==(const MapSlot&) const = default;
    };
}
