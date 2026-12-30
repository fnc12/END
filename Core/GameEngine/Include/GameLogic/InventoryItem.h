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

class UpgradeTemplate;

// One slot of a hero's inventory (ItemInventory): the item's upgrade (none: the slot is free) and the charges left (0
// for a permanent item).
struct InventoryItem {
    bool isFree() const;

    bool operator==(const InventoryItem&) const = default;

    const UpgradeTemplate* upgrade = nullptr;
    Int charges = 0;
};
