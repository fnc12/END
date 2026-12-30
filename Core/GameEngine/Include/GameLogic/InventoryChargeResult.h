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

// What using an item does to the inventory (ItemInventory::useCharge).
enum class InventoryChargeResult : std::int8_t {
    // One charge less, some are left.
    chargeUsed,
    // The last charge: the slot is free again.
    usedUp,
    // A permanent item: nothing changes.
    permanent,
    // The hero has no such item.
    notOwned,
};
