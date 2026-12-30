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

// What adding an item to an inventory does (ItemInventory::add) or would do (ItemInventory::checkAdd).
enum class InventoryAddResult : std::int8_t {
    // The item went into the first free slot of its kind.
    addedToFreeSlot,
    // The hero had the item: its charges went up.
    stacked,
    // A permanent item the hero has already: nothing changes.
    alreadyOwned,
    // The item's charges would go above its stack limit: nothing changes.
    stackFull,
    // No free slot of the item's kind: nothing changes.
    noFreeSlot,
    // The upgrade is not an item.
    notAnItem,
};
