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

/// The open map's slot rules as the Map Properties dialog shows them (map_slot_rules, map_rules,
/// map_slot_rules_check; the same as macos/Model/MapSlotRulesData.swift).
public sealed class MapSlotRulesData
{
    public List<MapSlotRule> Slots = [];
    /// map_rules' victory: no row is victory by the engine.
    public string Victory = "engine";
    /// map_rules' general_powers: no row is the general's powers as always.
    public string GeneralPowers = "on";
    /// map_rules' radar: no row is the radar as always.
    public string Radar = "normal";
    /// Why the game cannot play the rules, "" when it can.
    public string Problem = "";

    public bool IsEmpty => Slots.Count == 0 && Victory == "engine" && GeneralPowers == "on" && Radar == "normal";
}
