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

#include "Common/AsciiString.h"
#include "GameLogic/InventorySlotKind.h"

// An upgrade that a shop sells as an item of a hero's inventory (the Upgrade's INI fields InventorySlot,
// InventoryCharges, InventoryMaxCharges, InventoryUseCommand; END-CORRIDORS-PLAN-ru.md, iteration 2: the shop and the
// items). Owning the item is having the upgrade (Object::giveUpgrade), so the EA upgrade modules (StealthUpgrade, ...)
// give a passive item's effect; an active item is used with a special power button.
struct InventoryItemDefinition {
    // Whether the upgrade is an item at all (InventorySlot is set).
    bool isItem() const;

    // Whether the item is used up (it has charges): a permanent item (an air strike with a cooldown, a passive item)
    // has none.
    bool hasCharges() const;

    // The most charges the hero may hold of the item: InventoryMaxCharges, or one purchase's when it is not set.
    Int getStackLimit() const;

    InventorySlotKind slotKind = InventorySlotKind::none;

    // The charges one purchase gives; 0: a permanent item.
    Int chargesPerPurchase = 0;

    // InventoryMaxCharges; 0: one purchase's charges.
    Int maxCharges = 0;

    // The CommandButton an active item's slot shows (a SPECIAL_POWER button of a power the hero has).
    AsciiString useCommandName;
};
