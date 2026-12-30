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

#include "GameLogic/ItemInventory.h"
#include "GameLogic/Module/BehaviorModule.h"

#include <span>
#include <utility>
#include <vector>

class SpecialPowerModuleInterface;
class SpecialPowerTemplate;
class UpgradeTemplate;

class InventoryBehaviorModuleData : public BehaviorModuleData {
  public:
    static void buildFieldParse(MultiIniFieldParse& fieldParse);

    // The command bar's inventory buttons (the command set's INVENTORY_SLOT buttons 1 .. ActiveSlots).
    Int activeSlots = 3;

    // The portrait's upgrade icons (at most MAX_UPGRADE_CAMEO_UPGRADES are shown).
    Int passiveSlots = 5;
};

// A hero's inventory of items bought at a shop (ShopBehavior, END-CORRIDORS-PLAN-ru.md iteration 2), as in Warcraft 3.
// An item is an Upgrade with the Inventory* fields (InventoryItemDefinition): owning it is having the upgrade, so EA's
// upgrade modules give its effect (a passive item's StealthUpgrade); an active item's slot shows its use button, a
// SPECIAL_POWER button of a power module of the hero that the inventory allows only while the hero owns the item, and
// each use takes a charge. The items are logic state: saved with the object and in its CRC (Object::crc).
class InventoryBehavior : public BehaviorModule {

    MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE(InventoryBehavior, "InventoryBehavior")
    MAKE_STANDARD_MODULE_MACRO_WITH_MODULE_DATA(InventoryBehavior, InventoryBehaviorModuleData)

  public:
    InventoryBehavior(Thing* thing, const ModuleData* moduleData);
    // virtual destructor prototype provided by memory pool object

    InventoryBehavior* getInventoryBehavior() override;

    const ItemInventory& getInventory() const;

    // What adding one purchase of the item would do.
    InventoryAddResult checkAddItem(const UpgradeTemplate& upgrade) const;

    // One purchase of the item: into a free slot the hero gets the upgrade and the item's power is ready at once.
    InventoryAddResult addItem(const UpgradeTemplate& upgrade);

    // Whether the hero may use the power now (SpecialPowerModule::canDoSpecialPower): an item's power only while the
    // hero owns the item; any other power always.
    bool isSpecialPowerAllowed(const SpecialPowerTemplate& specialPowerTemplate) const;

    // The power fired (SpecialPowerModule::triggerSpecialPower): an item's power takes one of its charges; the last
    // one takes the upgrade away.
    void onSpecialPowerTriggered(const SpecialPowerTemplate& specialPowerTemplate);

    // The item whose use button fires the power; none when no item's does.
    const UpgradeTemplate* findItemOfSpecialPower(const SpecialPowerTemplate& specialPowerTemplate) const;

    // Every item taken out of the hero (player.take_inventory): each with its slot, its charges and the frame its power
    // is ready again; the hero loses their upgrades (what the upgrades' modules gave stays, as with a used-up item).
    std::vector<StoredInventoryItem> takeItems();

    // Items taken out of a hero given to this one (player.give_inventory, ItemInventory::put): an item put into a slot
    // gives its upgrade (a passive item's effect) and its power is ready at the frame it was (its cooldown went on
    // running). The items with no room here are given back.
    std::vector<StoredInventoryItem> giveItems(std::span<const StoredInventoryItem> storedItems);

    // The items into the object's CRC (Object::crc): the same as the save game's.
    void crcInventory(Xfer* xfer);

  private:
    SpecialPowerModuleInterface* findSpecialPowerModuleOfItem(const UpgradeTemplate& upgrade) const;
    void xferSlots(Xfer* xfer);
    void markControlBarDirty() const;
    const std::vector<std::pair<const SpecialPowerTemplate*, const UpgradeTemplate*>>& getItemPowers() const;

    ItemInventory inventory;

    // Every item's power (the use button's special power) and its item: the map's data, found once.
    mutable std::vector<std::pair<const SpecialPowerTemplate*, const UpgradeTemplate*>> itemPowers;
    mutable bool itemPowersFound = false;
};
