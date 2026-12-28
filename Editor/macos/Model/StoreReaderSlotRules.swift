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

// Reads the open map's slot rules from the store (written with the map's properties, under properties_revision).
import Foundation

extension StoreReader {
    func mapSlotRules() -> MapSlotRulesData {
        var result = MapSlotRulesData()
        rows("SELECT position, controller, controller_locked, factions, faction_hidden, difficulty, difficulty_locked, "
             + "start_positions, teams, starting_objects, starting_money FROM map_slot_rules ORDER BY position") { s in
            result.slots.append(MapSlotRule(position: Int(sqlite3_column_int64(s, 0)), controller: Self.text(s, 1),
                                            controllerLocked: sqlite3_column_int(s, 2) != 0, factions: Self.text(s, 3),
                                            factionHidden: sqlite3_column_int(s, 4) != 0, difficulty: Self.text(s, 5),
                                            difficultyLocked: sqlite3_column_int(s, 6) != 0,
                                            startPositions: Self.text(s, 7), teams: Self.text(s, 8),
                                            startingObjects: Self.text(s, 9), startingMoney: Self.text(s, 10)))
        }
        rows("SELECT value FROM map_rules WHERE key = 'victory'") { s in result.victory = Self.text(s, 0) }
        rows("SELECT value FROM map_rules WHERE key = 'general_powers'") { s in result.generalPowers = Self.text(s, 0) }
        rows("SELECT value FROM map_rules WHERE key = 'radar'") { s in result.radar = Self.text(s, 0) }
        rows("SELECT problem FROM map_slot_rules_check WHERE id = 1") { s in result.problem = Self.text(s, 0) }
        return result
    }
}
