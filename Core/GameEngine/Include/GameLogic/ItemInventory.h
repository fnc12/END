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

#include "GameLogic/InventoryAddResult.h"
#include "GameLogic/InventoryChargeResult.h"
#include "GameLogic/InventoryItem.h"
#include "GameLogic/InventorySlotKind.h"
#include "GameLogic/StoredInventoryItem.h"

#include <optional>
#include <vector>

struct InventoryItemDefinition;
class UpgradeTemplate;

// The items a hero owns (InventoryBehavior), as in Warcraft 3: a row of active slots (the command bar's inventory
// buttons, Z X C in the map Corridors) and a row of passive slots (the portrait's upgrade icons). An item keeps its
// slot until it is used up; a bought item takes the first free slot of its kind, or stacks onto the same item. Logic
// state (saved, in the object's CRC): deterministic, no engine calls.
class ItemInventory {
  public:
    ItemInventory() = default;
    ItemInventory(Int activeSlotCount, Int passiveSlotCount);

    // What add would do, with nothing changed.
    InventoryAddResult checkAdd(const UpgradeTemplate* upgrade, const InventoryItemDefinition& definition) const;

    // Adds one purchase of the item: its charges into the first free slot of its kind, or onto the slot that holds it.
    InventoryAddResult add(const UpgradeTemplate* upgrade, const InventoryItemDefinition& definition);

    // The item was used: one charge less; the last one frees the slot.
    InventoryChargeResult useCharge(const UpgradeTemplate* upgrade);

    // The item's slot freed; false when the hero has no such item.
    bool remove(const UpgradeTemplate* upgrade);

    // The charges left of the item (0 for a permanent one); none when the hero does not own it.
    std::optional<Int> getCharges(const UpgradeTemplate* upgrade) const;

    // The slots of the kind in their order (free ones too); no slots for InventorySlotKind::none.
    const std::vector<InventoryItem>& getSlots(InventorySlotKind slotKind) const;

    // Every item taken out, in slot order (active, then passive), each with its slot (no ready frame): every slot is
    // free.
    std::vector<StoredInventoryItem> takeAll();

    // An item taken out (takeAll) put back: into the slot it was in when that one is free, else into the first free
    // slot of its kind (addedToFreeSlot), or its charges onto the same item's (stacked, up to the stack limit). The
    // other results change nothing, as add's.
    InventoryAddResult put(const StoredInventoryItem& storedItem, const InventoryItemDefinition& definition);

    // A save game's slot put back (InventoryBehavior::xfer); nothing for an index past the slots.
    void setSlot(InventorySlotKind slotKind, size_t slotIndex, const InventoryItem& inventoryItem);

  private:
    std::vector<InventoryItem>* findSlots(InventorySlotKind slotKind);
    const InventoryItem* findItem(const UpgradeTemplate* upgrade) const;
    InventoryItem* findNonConstItem(const UpgradeTemplate* upgrade);

    std::vector<InventoryItem> activeSlots;
    std::vector<InventoryItem> passiveSlots;
    std::vector<InventoryItem> noSlots;
};
