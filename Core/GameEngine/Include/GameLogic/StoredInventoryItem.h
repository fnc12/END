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

#include "GameLogic/InventoryItem.h"
#include "GameLogic/InventorySlotKind.h"

// An item taken out of a hero's inventory (ItemInventory::takeAll), kept by his player while the hero is dead
// (player.take_inventory) and given to the next hero (player.give_inventory), as a Dota hero keeps his items: the slot
// it was in, its charges and the frame its power is ready again (0: no power, or ready), so a cooldown goes on running
// while it is kept. Logic state: saved with the player and in his CRC (Player::xfer, Player::crc).
struct StoredInventoryItem {
    bool operator==(const StoredInventoryItem&) const = default;

    InventorySlotKind slotKind = InventorySlotKind::none;
    UnsignedInt slotIndex = 0;
    InventoryItem inventoryItem;
    UnsignedInt specialPowerReadyFrame = 0;
};
