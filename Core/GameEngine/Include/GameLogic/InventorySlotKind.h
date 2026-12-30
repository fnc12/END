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

// Where an item of a hero's inventory goes (InventoryItemDefinition): an active item has a button on the command bar
// (an inventory slot of the hero's command set, used with its hotkey), a passive item an icon at the portrait and works
// while the hero owns it. None: the upgrade is not an item.
enum class InventorySlotKind : std::int8_t {
    none,
    active,
    passive,
};
