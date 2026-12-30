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

#include "GameLogic/Module/InventoryBehavior.h"

#include "Common/Upgrade.h"
#include "Common/Xfer.h"
#include "GameClient/ControlBar.h"
#include "GameClient/Drawable.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/InventoryItemDefinition.h"
#include "GameLogic/Module/SpecialPowerModule.h"
#include "GameLogic/Object.h"

#include <array>

void InventoryBehaviorModuleData::buildFieldParse(MultiIniFieldParse& fieldParse) {
    BehaviorModuleData::buildFieldParse(fieldParse);
    static const FieldParse dataFieldParse[] = {
        {"ActiveSlots", INI::parseInt, nullptr, offsetof(InventoryBehaviorModuleData, activeSlots)},
        {"PassiveSlots", INI::parseInt, nullptr, offsetof(InventoryBehaviorModuleData, passiveSlots)},
        {nullptr, nullptr, nullptr, 0},
    };
    fieldParse.add(dataFieldParse);
}

InventoryBehavior::InventoryBehavior(Thing* thing, const ModuleData* moduleData) :
    BehaviorModule(thing, moduleData), inventory(this->getInventoryBehaviorModuleData()->activeSlots,
                                                 this->getInventoryBehaviorModuleData()->passiveSlots) {}

InventoryBehavior::~InventoryBehavior() {}

InventoryBehavior* InventoryBehavior::getInventoryBehavior() {
    return this;
}

const ItemInventory& InventoryBehavior::getInventory() const {
    return this->inventory;
}

InventoryAddResult InventoryBehavior::checkAddItem(const UpgradeTemplate& upgrade) const {
    return this->inventory.checkAdd(&upgrade, upgrade.getInventoryItemDefinition());
}

InventoryAddResult InventoryBehavior::addItem(const UpgradeTemplate& upgrade) {
    const InventoryItemDefinition& definition = upgrade.getInventoryItemDefinition();
    const InventoryAddResult addResult = this->inventory.add(&upgrade, definition);
    if (addResult == InventoryAddResult::addedToFreeSlot) {
        this->getObject()->giveUpgrade(&upgrade);
        // A bought power is ready at once; its reload starts when it is used.
        if (SpecialPowerModuleInterface* specialPowerModule = this->findSpecialPowerModuleOfItem(upgrade)) {
            specialPowerModule->setReadyFrame(TheGameLogic->getFrame());
        }
    }
    if (addResult == InventoryAddResult::addedToFreeSlot || addResult == InventoryAddResult::stacked) {
        this->markControlBarDirty();
    }
    return addResult;
}

std::vector<StoredInventoryItem> InventoryBehavior::takeItems() {
    std::vector<StoredInventoryItem> storedItems = this->inventory.takeAll();
    Object& object = *this->getObject();
    for (StoredInventoryItem& storedItem: storedItems) {
        const UpgradeTemplate& upgrade = *storedItem.inventoryItem.upgrade;
        if (const SpecialPowerModuleInterface* specialPowerModule = this->findSpecialPowerModuleOfItem(upgrade)) {
            storedItem.specialPowerReadyFrame = specialPowerModule->getReadyFrame();
        }
        object.removeUpgrade(&upgrade);
    }
    if (!storedItems.empty()) {
        this->markControlBarDirty();
    }
    return storedItems;
}

std::vector<StoredInventoryItem> InventoryBehavior::giveItems(std::span<const StoredInventoryItem> storedItems) {
    std::vector<StoredInventoryItem> itemsWithoutRoom;
    bool inventoryChanged = false;
    for (const StoredInventoryItem& storedItem: storedItems) {
        if (storedItem.inventoryItem.upgrade == nullptr) {
            continue;
        }
        const UpgradeTemplate& upgrade = *storedItem.inventoryItem.upgrade;
        switch (this->inventory.put(storedItem, upgrade.getInventoryItemDefinition())) {
            case InventoryAddResult::addedToFreeSlot:
                this->getObject()->giveUpgrade(&upgrade);
                if (SpecialPowerModuleInterface* specialPowerModule = this->findSpecialPowerModuleOfItem(upgrade)) {
                    specialPowerModule->setReadyFrame(storedItem.specialPowerReadyFrame);
                }
                inventoryChanged = true;
                break;
            case InventoryAddResult::stacked:
                inventoryChanged = true;
                break;
            case InventoryAddResult::alreadyOwned:
            case InventoryAddResult::stackFull:
            case InventoryAddResult::noFreeSlot:
                itemsWithoutRoom.push_back(storedItem);
                break;
            case InventoryAddResult::notAnItem:
                break;
        }
    }
    if (inventoryChanged) {
        this->markControlBarDirty();
    }
    return itemsWithoutRoom;
}

SpecialPowerModuleInterface* InventoryBehavior::findSpecialPowerModuleOfItem(const UpgradeTemplate& upgrade) const {
    for (const auto& [specialPowerTemplate, itemUpgrade]: this->getItemPowers()) {
        if (itemUpgrade == &upgrade) {
            return this->getObject()->getSpecialPowerModule(specialPowerTemplate);
        }
    }
    return nullptr;
}

bool InventoryBehavior::isSpecialPowerAllowed(const SpecialPowerTemplate& specialPowerTemplate) const {
    const UpgradeTemplate* itemUpgrade = this->findItemOfSpecialPower(specialPowerTemplate);
    return itemUpgrade == nullptr || this->inventory.getCharges(itemUpgrade).has_value();
}

void InventoryBehavior::onSpecialPowerTriggered(const SpecialPowerTemplate& specialPowerTemplate) {
    const UpgradeTemplate* itemUpgrade = this->findItemOfSpecialPower(specialPowerTemplate);
    if (itemUpgrade == nullptr) {
        return;
    }
    const InventoryChargeResult chargeResult = this->inventory.useCharge(itemUpgrade);
    if (chargeResult == InventoryChargeResult::usedUp) {
        this->getObject()->removeUpgrade(itemUpgrade);
    }
    if (chargeResult == InventoryChargeResult::usedUp || chargeResult == InventoryChargeResult::chargeUsed) {
        this->markControlBarDirty();
    }
}

const UpgradeTemplate*
InventoryBehavior::findItemOfSpecialPower(const SpecialPowerTemplate& specialPowerTemplate) const {
    for (const auto& [itemSpecialPowerTemplate, itemUpgrade]: this->getItemPowers()) {
        if (itemSpecialPowerTemplate == &specialPowerTemplate) {
            return itemUpgrade;
        }
    }
    return nullptr;
}

const std::vector<std::pair<const SpecialPowerTemplate*, const UpgradeTemplate*>>&
InventoryBehavior::getItemPowers() const {
    if (this->itemPowersFound || TheUpgradeCenter == nullptr || TheControlBar == nullptr) {
        return this->itemPowers;
    }
    this->itemPowersFound = true;
    for (const UpgradeTemplate* upgrade = TheUpgradeCenter->firstUpgradeTemplate(); upgrade != nullptr;
         upgrade = upgrade->friend_getNext()) {
        const InventoryItemDefinition& definition = upgrade->getInventoryItemDefinition();
        if (definition.slotKind != InventorySlotKind::active || definition.useCommandName.isEmpty()) {
            continue;
        }
        if (const CommandButton* useButton = TheControlBar->findCommandButton(definition.useCommandName)) {
            if (const SpecialPowerTemplate* specialPowerTemplate = useButton->getSpecialPowerTemplate()) {
                this->itemPowers.emplace_back(specialPowerTemplate, upgrade);
            }
        }
    }
    return this->itemPowers;
}

void InventoryBehavior::markControlBarDirty() const {
    const Drawable* drawable = this->getObject()->getDrawable();
    if (TheControlBar != nullptr && drawable != nullptr && drawable->isSelected()) {
        TheControlBar->markUIDirty();
    }
}

void InventoryBehavior::xferSlots(Xfer* xfer) {
    for (const InventorySlotKind slotKind: std::array{InventorySlotKind::active, InventorySlotKind::passive}) {
        const std::vector<InventoryItem>& slots = this->inventory.getSlots(slotKind);
        UnsignedShort slotCount = static_cast<UnsignedShort>(slots.size());
        xfer->xferUnsignedShort(&slotCount);
        for (size_t slotIndex = 0; slotIndex < slotCount; ++slotIndex) {
            InventoryItem inventoryItem;
            if (slotIndex < slots.size()) {
                inventoryItem = slots.at(slotIndex);
            }
            AsciiString upgradeName;
            if (inventoryItem.upgrade != nullptr) {
                upgradeName = inventoryItem.upgrade->getUpgradeName();
            }
            xfer->xferAsciiString(&upgradeName);
            xfer->xferInt(&inventoryItem.charges);
            if (xfer->getXferMode() == XFER_LOAD) {
                inventoryItem.upgrade = upgradeName.isEmpty() ? nullptr : TheUpgradeCenter->findUpgrade(upgradeName);
                this->inventory.setSlot(slotKind, slotIndex, inventoryItem);
            }
        }
    }
}

void InventoryBehavior::crcInventory(Xfer* xfer) {
    this->xferSlots(xfer);
}

void InventoryBehavior::crc(Xfer* xfer) {
    BehaviorModule::crc(xfer);
}

void InventoryBehavior::xfer(Xfer* xfer) {
    XferVersion currentVersion = 1;
    XferVersion version = currentVersion;
    xfer->xferVersion(&version, currentVersion);
    BehaviorModule::xfer(xfer);
    this->xferSlots(xfer);
}

void InventoryBehavior::loadPostProcess() {
    BehaviorModule::loadPostProcess();
}
