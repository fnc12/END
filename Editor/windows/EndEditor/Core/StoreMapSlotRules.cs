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

namespace EndEditor.Core;

/// Reads the open map's slot rules from the store (written with the map's properties, under properties_revision).
public sealed partial class StoreReader
{
    public MapSlotRulesData MapSlotRules()
    {
        var result = new MapSlotRulesData();
        Rows("SELECT position, controller, controller_locked, factions, faction_hidden, difficulty, difficulty_locked, " +
             "start_positions, teams, starting_objects, starting_money FROM map_slot_rules ORDER BY position",
             r => result.Slots.Add(new MapSlotRule(r.GetInt64(0), Text(r, 1), r.GetInt32(2) != 0, Text(r, 3), r.GetInt32(4) != 0,
                                                   Text(r, 5), r.GetInt32(6) != 0, Text(r, 7), Text(r, 8), Text(r, 9),
                                                   Text(r, 10))));
        Rows("SELECT value FROM map_rules WHERE key = 'victory'", r => result.Victory = Text(r, 0));
        Rows("SELECT value FROM map_rules WHERE key = 'general_powers'", r => result.GeneralPowers = Text(r, 0));
        Rows("SELECT value FROM map_rules WHERE key = 'radar'", r => result.Radar = Text(r, 0));
        Rows("SELECT problem FROM map_slot_rules_check WHERE id = 1", r => result.Problem = Text(r, 0));
        return result;
    }
}
