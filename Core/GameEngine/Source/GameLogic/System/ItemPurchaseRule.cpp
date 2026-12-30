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

#include "GameLogic/ItemPurchaseRule.h"

#include "GameLogic/ItemPurchaseServices.h"

ItemPurchaseResult ItemPurchaseRule::purchase(ItemPurchaseServices& itemPurchaseServices) const {
    if (!itemPurchaseServices.isShop()) {
        return ItemPurchaseResult::noShop;
    }
    if (!itemPurchaseServices.isCustomer()) {
        return ItemPurchaseResult::notACustomer;
    }
    if (!itemPurchaseServices.sellsItem()) {
        return ItemPurchaseResult::notSold;
    }
    if (!itemPurchaseServices.findHeroInRange()) {
        return ItemPurchaseResult::noHeroInRange;
    }
    const InventoryAddResult addResult = itemPurchaseServices.checkAddItem();
    if (addResult != InventoryAddResult::addedToFreeSlot && addResult != InventoryAddResult::stacked) {
        return ItemPurchaseResult::noRoom;
    }
    const Int itemCost = itemPurchaseServices.getItemCost();
    if (itemPurchaseServices.getMoney() < itemCost) {
        return ItemPurchaseResult::notEnoughMoney;
    }
    itemPurchaseServices.withdrawMoney(itemCost);
    itemPurchaseServices.addItem();
    return ItemPurchaseResult::bought;
}

std::string_view ItemPurchaseRule::getResultName(ItemPurchaseResult purchaseResult) const {
    switch (purchaseResult) {
        case ItemPurchaseResult::bought:
            return "bought";
        case ItemPurchaseResult::noShop:
            return "noShop";
        case ItemPurchaseResult::notACustomer:
            return "notACustomer";
        case ItemPurchaseResult::notSold:
            return "notSold";
        case ItemPurchaseResult::noHeroInRange:
            return "noHeroInRange";
        case ItemPurchaseResult::noRoom:
            return "noRoom";
        case ItemPurchaseResult::notEnoughMoney:
            return "notEnoughMoney";
    }
    return "unknown";
}
