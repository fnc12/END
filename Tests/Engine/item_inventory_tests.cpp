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

// ItemInventory (GameLogic/ItemInventory.h): a hero's items in active and passive slots, taken out and put back. One
// test case per function, a section per branch; the upgrades are distinct fake addresses (the inventory only compares
// them).
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "GameLogic/InventoryItemDefinition.h"
#include "GameLogic/ItemInventory.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace {
    const UpgradeTemplate* fakeUpgrade(std::uintptr_t address) {
        return reinterpret_cast<const UpgradeTemplate*>(address);
    }

    const UpgradeTemplate* const healKit = fakeUpgrade(0x1000);
    const UpgradeTemplate* const airStrike = fakeUpgrade(0x2000);
    const UpgradeTemplate* const camouflage = fakeUpgrade(0x3000);
    const UpgradeTemplate* const grenade = fakeUpgrade(0x4000);

    // One charge a purchase, up to 3.
    InventoryItemDefinition healKitDefinition() {
        return InventoryItemDefinition{.slotKind = InventorySlotKind::active,
                                       .chargesPerPurchase = 1,
                                       .maxCharges = 3,
                                       .useCommandName = "Command_HealKit"};
    }

    InventoryItemDefinition airStrikeDefinition() {
        return InventoryItemDefinition{.slotKind = InventorySlotKind::active, .useCommandName = "Command_AirStrike"};
    }

    InventoryItemDefinition camouflageDefinition() {
        return InventoryItemDefinition{.slotKind = InventorySlotKind::passive};
    }

    std::vector<InventoryItem> slotsOf(std::vector<InventoryItem> inventoryItems) {
        return inventoryItems;
    }
}  // namespace

TEST_CASE("ItemInventory", "[checkAdd]") {
    ItemInventory itemInventory(2, 1);

    SECTION("an upgrade that is not an item: notAnItem") {
        CHECK(itemInventory.checkAdd(healKit, InventoryItemDefinition{}) == InventoryAddResult::notAnItem);
    }
    SECTION("no upgrade: notAnItem") {
        CHECK(itemInventory.checkAdd(nullptr, healKitDefinition()) == InventoryAddResult::notAnItem);
    }
    SECTION("a new item with a free slot of its kind: addedToFreeSlot, nothing changed") {
        CHECK(itemInventory.checkAdd(healKit, healKitDefinition()) == InventoryAddResult::addedToFreeSlot);
        CHECK(itemInventory.getSlots(InventorySlotKind::active) == slotsOf({{}, {}}));
    }
    SECTION("an owned item with charges below the limit: stacked") {
        itemInventory.add(healKit, healKitDefinition());

        CHECK(itemInventory.checkAdd(healKit, healKitDefinition()) == InventoryAddResult::stacked);
        CHECK(itemInventory.getCharges(healKit) == std::optional<Int>(1));
    }
    SECTION("an owned item at its limit: stackFull") {
        itemInventory.add(healKit, healKitDefinition());
        itemInventory.add(healKit, healKitDefinition());
        itemInventory.add(healKit, healKitDefinition());

        CHECK(itemInventory.checkAdd(healKit, healKitDefinition()) == InventoryAddResult::stackFull);
    }
    SECTION("an owned permanent item: alreadyOwned") {
        itemInventory.add(airStrike, airStrikeDefinition());

        CHECK(itemInventory.checkAdd(airStrike, airStrikeDefinition()) == InventoryAddResult::alreadyOwned);
    }
    SECTION("the slots of its kind taken: noFreeSlot, though the other kind has room") {
        itemInventory.add(healKit, healKitDefinition());
        itemInventory.add(airStrike, airStrikeDefinition());

        CHECK(itemInventory.checkAdd(grenade, healKitDefinition()) == InventoryAddResult::noFreeSlot);
        CHECK(itemInventory.checkAdd(camouflage, camouflageDefinition()) == InventoryAddResult::addedToFreeSlot);
    }
}

TEST_CASE("ItemInventory", "[add]") {
    ItemInventory itemInventory(3, 2);

    SECTION("active items take the first free active slot in turn") {
        CHECK(itemInventory.add(healKit, healKitDefinition()) == InventoryAddResult::addedToFreeSlot);
        CHECK(itemInventory.add(airStrike, airStrikeDefinition()) == InventoryAddResult::addedToFreeSlot);

        CHECK(itemInventory.getSlots(InventorySlotKind::active) ==
              slotsOf({{.upgrade = healKit, .charges = 1}, {.upgrade = airStrike, .charges = 0}, {}}));
        CHECK(itemInventory.getSlots(InventorySlotKind::passive) == slotsOf({{}, {}}));
    }
    SECTION("a passive item goes into the passive slots") {
        CHECK(itemInventory.add(camouflage, camouflageDefinition()) == InventoryAddResult::addedToFreeSlot);

        CHECK(itemInventory.getSlots(InventorySlotKind::passive) ==
              slotsOf({{.upgrade = camouflage, .charges = 0}, {}}));
        CHECK(itemInventory.getSlots(InventorySlotKind::active) == slotsOf({{}, {}, {}}));
    }
    SECTION("a second purchase stacks onto the slot that holds the item") {
        itemInventory.add(healKit, healKitDefinition());

        CHECK(itemInventory.add(healKit, healKitDefinition()) == InventoryAddResult::stacked);
        CHECK(itemInventory.getSlots(InventorySlotKind::active) ==
              slotsOf({{.upgrade = healKit, .charges = 2}, {}, {}}));
    }
    SECTION("a refused one changes nothing") {
        itemInventory.add(airStrike, airStrikeDefinition());

        CHECK(itemInventory.add(airStrike, airStrikeDefinition()) == InventoryAddResult::alreadyOwned);
        CHECK(itemInventory.getSlots(InventorySlotKind::active) ==
              slotsOf({{.upgrade = airStrike, .charges = 0}, {}, {}}));
    }
    SECTION("a freed slot in the middle is taken first") {
        itemInventory.add(healKit, healKitDefinition());
        itemInventory.add(airStrike, airStrikeDefinition());
        itemInventory.remove(healKit);

        CHECK(itemInventory.add(grenade, healKitDefinition()) == InventoryAddResult::addedToFreeSlot);
        CHECK(itemInventory.getSlots(InventorySlotKind::active) ==
              slotsOf({{.upgrade = grenade, .charges = 1}, {.upgrade = airStrike, .charges = 0}, {}}));
    }
}

TEST_CASE("ItemInventory", "[useCharge]") {
    ItemInventory itemInventory(3, 2);

    SECTION("not owned: notOwned") {
        CHECK(itemInventory.useCharge(healKit) == InventoryChargeResult::notOwned);
    }
    SECTION("charges left after the use: chargeUsed, the slot keeps the item") {
        itemInventory.add(healKit, healKitDefinition());
        itemInventory.add(healKit, healKitDefinition());

        CHECK(itemInventory.useCharge(healKit) == InventoryChargeResult::chargeUsed);
        CHECK(itemInventory.getSlots(InventorySlotKind::active) ==
              slotsOf({{.upgrade = healKit, .charges = 1}, {}, {}}));
    }
    SECTION("the last charge: usedUp, the slot is free and the items after it stay in theirs") {
        itemInventory.add(healKit, healKitDefinition());
        itemInventory.add(airStrike, airStrikeDefinition());

        CHECK(itemInventory.useCharge(healKit) == InventoryChargeResult::usedUp);
        CHECK(itemInventory.getSlots(InventorySlotKind::active) ==
              slotsOf({{}, {.upgrade = airStrike, .charges = 0}, {}}));
        CHECK(itemInventory.getCharges(healKit) == std::nullopt);
    }
    SECTION("a permanent item: permanent, nothing changes") {
        itemInventory.add(airStrike, airStrikeDefinition());

        CHECK(itemInventory.useCharge(airStrike) == InventoryChargeResult::permanent);
        CHECK(itemInventory.getCharges(airStrike) == std::optional<Int>(0));
    }
}

TEST_CASE("ItemInventory", "[remove]") {
    ItemInventory itemInventory(3, 2);

    SECTION("not owned: false") {
        CHECK_FALSE(itemInventory.remove(camouflage));
    }
    SECTION("owned: true, its slot is free") {
        itemInventory.add(camouflage, camouflageDefinition());

        CHECK(itemInventory.remove(camouflage));
        CHECK(itemInventory.getSlots(InventorySlotKind::passive) == slotsOf({{}, {}}));
    }
}

TEST_CASE("ItemInventory", "[getCharges]") {
    ItemInventory itemInventory(3, 2);

    SECTION("not owned: none") {
        CHECK(itemInventory.getCharges(healKit) == std::nullopt);
    }
    SECTION("no upgrade: none") {
        CHECK(itemInventory.getCharges(nullptr) == std::nullopt);
    }
    SECTION("an active item: its charges") {
        itemInventory.add(healKit, healKitDefinition());

        CHECK(itemInventory.getCharges(healKit) == std::optional<Int>(1));
    }
    SECTION("a passive item: 0") {
        itemInventory.add(camouflage, camouflageDefinition());

        CHECK(itemInventory.getCharges(camouflage) == std::optional<Int>(0));
    }
}

TEST_CASE("ItemInventory", "[getSlots]") {
    SECTION("the counts of the constructor, all free") {
        const ItemInventory itemInventory(3, 5);

        CHECK(itemInventory.getSlots(InventorySlotKind::active).size() == 3);
        CHECK(itemInventory.getSlots(InventorySlotKind::passive).size() == 5);
    }
    SECTION("none: no slots") {
        const ItemInventory itemInventory(3, 5);

        CHECK(itemInventory.getSlots(InventorySlotKind::none).empty());
    }
    SECTION("a negative count: no slots of that kind") {
        const ItemInventory itemInventory(-1, 2);

        CHECK(itemInventory.getSlots(InventorySlotKind::active).empty());
    }
}

TEST_CASE("ItemInventory", "[setSlot]") {
    ItemInventory itemInventory(2, 1);

    SECTION("a slot within the row: put there") {
        itemInventory.setSlot(InventorySlotKind::active, 1, {.upgrade = healKit, .charges = 2});

        CHECK(itemInventory.getSlots(InventorySlotKind::active) == slotsOf({{}, {.upgrade = healKit, .charges = 2}}));
        CHECK(itemInventory.getCharges(healKit) == std::optional<Int>(2));
    }
    SECTION("an index past the row: nothing") {
        itemInventory.setSlot(InventorySlotKind::passive, 1, {.upgrade = camouflage, .charges = 0});

        CHECK(itemInventory.getSlots(InventorySlotKind::passive) == slotsOf({{}}));
    }
    SECTION("none: nothing") {
        itemInventory.setSlot(InventorySlotKind::none, 0, {.upgrade = camouflage, .charges = 0});

        CHECK(itemInventory.getCharges(camouflage) == std::nullopt);
    }
}

TEST_CASE("ItemInventory", "[takeAll]") {
    ItemInventory itemInventory(3, 2);

    SECTION("no items: none taken") {
        CHECK(itemInventory.takeAll().empty());
    }
    SECTION("every item with its slot, active first; every slot is free after") {
        itemInventory.add(healKit, healKitDefinition());
        itemInventory.add(healKit, healKitDefinition());
        itemInventory.add(airStrike, airStrikeDefinition());
        itemInventory.add(camouflage, camouflageDefinition());
        itemInventory.useCharge(healKit);
        itemInventory.useCharge(healKit);

        const std::vector<StoredInventoryItem> expectedItems{
            {.slotKind = InventorySlotKind::active,
             .slotIndex = 1,
             .inventoryItem = {.upgrade = airStrike, .charges = 0}},
            {.slotKind = InventorySlotKind::passive,
             .slotIndex = 0,
             .inventoryItem = {.upgrade = camouflage, .charges = 0}},
        };
        CHECK(itemInventory.takeAll() == expectedItems);
        CHECK(itemInventory.getSlots(InventorySlotKind::active) == slotsOf({{}, {}, {}}));
        CHECK(itemInventory.getSlots(InventorySlotKind::passive) == slotsOf({{}, {}}));
    }
    SECTION("an item with charges keeps them") {
        itemInventory.add(airStrike, airStrikeDefinition());
        itemInventory.add(healKit, healKitDefinition());
        itemInventory.add(healKit, healKitDefinition());

        const std::vector<StoredInventoryItem> expectedItems{
            {.slotKind = InventorySlotKind::active,
             .slotIndex = 0,
             .inventoryItem = {.upgrade = airStrike, .charges = 0}},
            {.slotKind = InventorySlotKind::active,
             .slotIndex = 1,
             .inventoryItem = {.upgrade = healKit, .charges = 2}},
        };
        CHECK(itemInventory.takeAll() == expectedItems);
        CHECK(itemInventory.getCharges(healKit) == std::nullopt);
    }
}

TEST_CASE("ItemInventory", "[put]") {
    ItemInventory itemInventory(3, 2);
    const StoredInventoryItem storedHealKits{.slotKind = InventorySlotKind::active,
                                             .slotIndex = 2,
                                             .inventoryItem = {.upgrade = healKit, .charges = 2}};

    SECTION("no upgrade: notAnItem, nothing changed") {
        const StoredInventoryItem storedNothing{.slotKind = InventorySlotKind::active, .slotIndex = 0};

        CHECK(itemInventory.put(storedNothing, healKitDefinition()) == InventoryAddResult::notAnItem);
        CHECK(itemInventory.getSlots(InventorySlotKind::active) == slotsOf({{}, {}, {}}));
    }
    SECTION("an upgrade that is not an item: notAnItem") {
        CHECK(itemInventory.put(storedHealKits, InventoryItemDefinition{}) == InventoryAddResult::notAnItem);
    }
    SECTION("its own slot free: put there with its charges") {
        CHECK(itemInventory.put(storedHealKits, healKitDefinition()) == InventoryAddResult::addedToFreeSlot);
        CHECK(itemInventory.getSlots(InventorySlotKind::active) ==
              slotsOf({{}, {}, {.upgrade = healKit, .charges = 2}}));
    }
    SECTION("its own slot taken: the first free slot of its kind") {
        itemInventory.setSlot(InventorySlotKind::active, 2, {.upgrade = grenade, .charges = 1});

        CHECK(itemInventory.put(storedHealKits, healKitDefinition()) == InventoryAddResult::addedToFreeSlot);
        CHECK(itemInventory.getSlots(InventorySlotKind::active) ==
              slotsOf({{.upgrade = healKit, .charges = 2}, {}, {.upgrade = grenade, .charges = 1}}));
    }
    SECTION("its slot past the row: the first free slot of its kind") {
        ItemInventory smallInventory(1, 1);

        CHECK(smallInventory.put(storedHealKits, healKitDefinition()) == InventoryAddResult::addedToFreeSlot);
        CHECK(smallInventory.getSlots(InventorySlotKind::active) == slotsOf({{.upgrade = healKit, .charges = 2}}));
    }
    SECTION("kept as another kind than the item's now: the first free slot of the item's kind") {
        const StoredInventoryItem storedCamouflage{.slotKind = InventorySlotKind::active,
                                                   .slotIndex = 1,
                                                   .inventoryItem = {.upgrade = camouflage, .charges = 0}};

        CHECK(itemInventory.put(storedCamouflage, camouflageDefinition()) == InventoryAddResult::addedToFreeSlot);
        CHECK(itemInventory.getSlots(InventorySlotKind::passive) ==
              slotsOf({{.upgrade = camouflage, .charges = 0}, {}}));
        CHECK(itemInventory.getSlots(InventorySlotKind::active) == slotsOf({{}, {}, {}}));
    }
    SECTION("the same item owned, room for the charges: stacked") {
        itemInventory.add(healKit, healKitDefinition());

        CHECK(itemInventory.put(storedHealKits, healKitDefinition()) == InventoryAddResult::stacked);
        CHECK(itemInventory.getSlots(InventorySlotKind::active) ==
              slotsOf({{.upgrade = healKit, .charges = 3}, {}, {}}));
    }
    SECTION("the same item owned, the charges above its limit: stackFull, nothing changed") {
        itemInventory.add(healKit, healKitDefinition());
        itemInventory.add(healKit, healKitDefinition());

        CHECK(itemInventory.put(storedHealKits, healKitDefinition()) == InventoryAddResult::stackFull);
        CHECK(itemInventory.getCharges(healKit) == std::optional<Int>(2));
    }
    SECTION("the same permanent item owned: alreadyOwned") {
        itemInventory.add(airStrike, airStrikeDefinition());
        const StoredInventoryItem storedAirStrike{.slotKind = InventorySlotKind::active,
                                                  .slotIndex = 1,
                                                  .inventoryItem = {.upgrade = airStrike, .charges = 0}};

        CHECK(itemInventory.put(storedAirStrike, airStrikeDefinition()) == InventoryAddResult::alreadyOwned);
        CHECK(itemInventory.getSlots(InventorySlotKind::active) ==
              slotsOf({{.upgrade = airStrike, .charges = 0}, {}, {}}));
    }
    SECTION("every slot of its kind taken: noFreeSlot") {
        itemInventory.add(airStrike, airStrikeDefinition());
        itemInventory.setSlot(InventorySlotKind::active, 1, {.upgrade = grenade, .charges = 1});
        itemInventory.setSlot(InventorySlotKind::active, 2, {.upgrade = camouflage, .charges = 1});

        CHECK(itemInventory.put(storedHealKits, healKitDefinition()) == InventoryAddResult::noFreeSlot);
        CHECK(itemInventory.getCharges(healKit) == std::nullopt);
    }
    SECTION("taken and put back: the same slots") {
        itemInventory.add(healKit, healKitDefinition());
        itemInventory.add(airStrike, airStrikeDefinition());
        itemInventory.add(camouflage, camouflageDefinition());
        itemInventory.useCharge(healKit);
        itemInventory.add(grenade, healKitDefinition());
        const std::vector<InventoryItem> activeSlots = itemInventory.getSlots(InventorySlotKind::active);
        const std::vector<InventoryItem> passiveSlots = itemInventory.getSlots(InventorySlotKind::passive);
        ItemInventory nextInventory(3, 2);

        for (const StoredInventoryItem& storedItem: itemInventory.takeAll()) {
            InventoryItemDefinition definition = healKitDefinition();
            if (storedItem.inventoryItem.upgrade == airStrike) {
                definition = airStrikeDefinition();
            } else if (storedItem.inventoryItem.upgrade == camouflage) {
                definition = camouflageDefinition();
            }
            CHECK(nextInventory.put(storedItem, definition) == InventoryAddResult::addedToFreeSlot);
        }

        CHECK(nextInventory.getSlots(InventorySlotKind::active) == activeSlots);
        CHECK(nextInventory.getSlots(InventorySlotKind::passive) == passiveSlots);
    }
}
