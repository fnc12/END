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

#include "GameLogic/ItemPurchaseResult.h"

#include <string_view>

class ItemPurchaseServices;

// A hero buys an item at a shop (END-CORRIDORS-PLAN-ru.md, iteration 2: the shop and the items), as in Warcraft 3: the
// player selects a shop of his own or his ally's and clicks an item's button; the item goes to his hero closest to the
// shop within the shop's radius. Logic code (it runs in every player's game from the message MSG_PURCHASE_ITEM):
// deterministic, no state.
class ItemPurchaseRule {
  public:
    // Checks the purchase in the order of ItemPurchaseResult and, when nothing refuses it, takes the money and gives
    // the item.
    ItemPurchaseResult purchase(ItemPurchaseServices& itemPurchaseServices) const;

    // The result's name in the tests' lines ("TEST_MAP purchase ... result=bought"): the enumerator's.
    std::string_view getResultName(ItemPurchaseResult purchaseResult) const;
};
