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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/ItemInventory.h"

#include "GameLogic/InventoryItemDefinition.h"

#include <algorithm>

ItemInventory::ItemInventory(Int activeSlotCount, Int passiveSlotCount) :
    activeSlots(static_cast<size_t>(std::max(activeSlotCount, 0))),
    passiveSlots(static_cast<size_t>(std::max(passiveSlotCount, 0))) {}

InventoryAddResult ItemInventory::checkAdd(const UpgradeTemplate* upgrade,
                                           const InventoryItemDefinition& definition) const {
    if (upgrade == nullptr || !definition.isItem()) {
        return InventoryAddResult::notAnItem;
    }
    if (const InventoryItem* ownedItem = this->findItem(upgrade)) {
        if (!definition.hasCharges()) {
            return InventoryAddResult::alreadyOwned;
        }
        if (ownedItem->charges + definition.chargesPerPurchase > definition.getStackLimit()) {
            return InventoryAddResult::stackFull;
        }
        return InventoryAddResult::stacked;
    }
    for (const InventoryItem& inventoryItem: this->getSlots(definition.slotKind)) {
        if (inventoryItem.isFree()) {
            return InventoryAddResult::addedToFreeSlot;
        }
    }
    return InventoryAddResult::noFreeSlot;
}

InventoryAddResult ItemInventory::add(const UpgradeTemplate* upgrade, const InventoryItemDefinition& definition) {
    const InventoryAddResult addResult = this->checkAdd(upgrade, definition);
    if (addResult == InventoryAddResult::stacked) {
        this->findNonConstItem(upgrade)->charges += definition.chargesPerPurchase;
    } else if (addResult == InventoryAddResult::addedToFreeSlot) {
        for (InventoryItem& inventoryItem: *this->findSlots(definition.slotKind)) {
            if (inventoryItem.isFree()) {
                inventoryItem = InventoryItem{.upgrade = upgrade, .charges = definition.chargesPerPurchase};
                break;
            }
        }
    }
    return addResult;
}

InventoryChargeResult ItemInventory::useCharge(const UpgradeTemplate* upgrade) {
    InventoryItem* ownedItem = this->findNonConstItem(upgrade);
    if (ownedItem == nullptr) {
        return InventoryChargeResult::notOwned;
    }
    if (ownedItem->charges <= 0) {
        return InventoryChargeResult::permanent;
    }
    ownedItem->charges -= 1;
    if (ownedItem->charges == 0) {
        *ownedItem = InventoryItem{};
        return InventoryChargeResult::usedUp;
    }
    return InventoryChargeResult::chargeUsed;
}

std::vector<StoredInventoryItem> ItemInventory::takeAll() {
    std::vector<StoredInventoryItem> storedItems;
    for (const InventorySlotKind slotKind: {InventorySlotKind::active, InventorySlotKind::passive}) {
        std::vector<InventoryItem>& slots = *this->findSlots(slotKind);
        for (size_t slotIndex = 0; slotIndex < slots.size(); ++slotIndex) {
            InventoryItem& inventoryItem = slots.at(slotIndex);
            if (inventoryItem.isFree()) {
                continue;
            }
            storedItems.push_back(StoredInventoryItem{.slotKind = slotKind,
                                                      .slotIndex = static_cast<UnsignedInt>(slotIndex),
                                                      .inventoryItem = inventoryItem});
            inventoryItem = InventoryItem{};
        }
    }
    return storedItems;
}

InventoryAddResult ItemInventory::put(const StoredInventoryItem& storedItem,
                                      const InventoryItemDefinition& definition) {
    const UpgradeTemplate* upgrade = storedItem.inventoryItem.upgrade;
    if (upgrade == nullptr || !definition.isItem()) {
        return InventoryAddResult::notAnItem;
    }
    if (InventoryItem* ownedItem = this->findNonConstItem(upgrade)) {
        if (!definition.hasCharges()) {
            return InventoryAddResult::alreadyOwned;
        }
        if (ownedItem->charges + storedItem.inventoryItem.charges > definition.getStackLimit()) {
            return InventoryAddResult::stackFull;
        }
        ownedItem->charges += storedItem.inventoryItem.charges;
        return InventoryAddResult::stacked;
    }
    std::vector<InventoryItem>* slots = this->findSlots(definition.slotKind);
    if (slots == nullptr) {
        return InventoryAddResult::notAnItem;
    }
    if (storedItem.slotKind == definition.slotKind && storedItem.slotIndex < slots->size() &&
        slots->at(storedItem.slotIndex).isFree()) {
        slots->at(storedItem.slotIndex) = storedItem.inventoryItem;
        return InventoryAddResult::addedToFreeSlot;
    }
    for (InventoryItem& inventoryItem: *slots) {
        if (inventoryItem.isFree()) {
            inventoryItem = storedItem.inventoryItem;
            return InventoryAddResult::addedToFreeSlot;
        }
    }
    return InventoryAddResult::noFreeSlot;
}

bool ItemInventory::remove(const UpgradeTemplate* upgrade) {
    InventoryItem* ownedItem = this->findNonConstItem(upgrade);
    if (ownedItem == nullptr) {
        return false;
    }
    *ownedItem = InventoryItem{};
    return true;
}

std::optional<Int> ItemInventory::getCharges(const UpgradeTemplate* upgrade) const {
    if (const InventoryItem* ownedItem = this->findItem(upgrade)) {
        return ownedItem->charges;
    }
    return std::nullopt;
}

const std::vector<InventoryItem>& ItemInventory::getSlots(InventorySlotKind slotKind) const {
    switch (slotKind) {
        case InventorySlotKind::active:
            return this->activeSlots;
        case InventorySlotKind::passive:
            return this->passiveSlots;
        case InventorySlotKind::none:
            break;
    }
    return this->noSlots;
}

void ItemInventory::setSlot(InventorySlotKind slotKind, size_t slotIndex, const InventoryItem& inventoryItem) {
    std::vector<InventoryItem>* slots = this->findSlots(slotKind);
    if (slots != nullptr && slotIndex < slots->size()) {
        slots->at(slotIndex) = inventoryItem;
    }
}

std::vector<InventoryItem>* ItemInventory::findSlots(InventorySlotKind slotKind) {
    switch (slotKind) {
        case InventorySlotKind::active:
            return &this->activeSlots;
        case InventorySlotKind::passive:
            return &this->passiveSlots;
        case InventorySlotKind::none:
            break;
    }
    return nullptr;
}

const InventoryItem* ItemInventory::findItem(const UpgradeTemplate* upgrade) const {
    if (upgrade == nullptr) {
        return nullptr;
    }
    for (const std::vector<InventoryItem>* slots: {&this->activeSlots, &this->passiveSlots}) {
        for (const InventoryItem& inventoryItem: *slots) {
            if (inventoryItem.upgrade == upgrade) {
                return &inventoryItem;
            }
        }
    }
    return nullptr;
}

InventoryItem* ItemInventory::findNonConstItem(const UpgradeTemplate* upgrade) {
    return const_cast<InventoryItem*>(this->findItem(upgrade));
}
