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

// A slot rule of the open map (the store's map_slot_rules: the END map's map_slots). The values are those
// map.slots.set takes; the core checks them (map_slot_rules_check).

/// One slot of the lobby as the map allows it.
struct MapSlotRule: Equatable, Hashable, Identifiable {
    var position = 0
    var controller = "any"  // human, computer, map, any
    var controllerLocked = false
    var factions = ""  // PlayerTemplate names separated by ';', "" the lobby's list
    var factionHidden = false
    var difficulty = ""  // easy, medium, hard, "" the lobby's
    var difficultyLocked = false
    var startPositions = ""  // numbers separated by ';', "" any, "none" no start position
    var teams = ""  // numbers separated by ';', "" any
    var startingObjects = "faction"  // faction, none
    var startingMoney = ""  // a number from 0, "" the lobby's money
    var id: Int { position }
}
