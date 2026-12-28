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

/// A slot rule of the open map (the store's map_slot_rules: the END map's map_slots), with the values map.slots.set
/// takes: Controller human, computer, map or any; Difficulty easy, medium, hard or "" (the lobby's); Factions
/// PlayerTemplate names separated by ';' ("" the lobby's list); StartPositions and Teams numbers separated by ';'
/// ("" any, StartPositions "none" no start position); StartingObjects faction or none; StartingMoney a number from 0
/// ("" the lobby's money).
public sealed record MapSlotRule(long Position, string Controller, bool ControllerLocked, string Factions, bool FactionHidden,
                                 string Difficulty, bool DifficultyLocked, string StartPositions, string Teams,
                                 string StartingObjects, string StartingMoney);
