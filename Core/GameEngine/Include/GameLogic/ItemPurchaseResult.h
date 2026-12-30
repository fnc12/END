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

// What a player's click on a shop's item button did (ItemPurchaseRule::purchase, MSG_PURCHASE_ITEM).
enum class ItemPurchaseResult : std::int8_t {
    // The money paid, the item in the hero's inventory.
    bought,
    // The clicked object is gone, dead or not a shop.
    noShop,
    // The shop is an enemy's: it sells to its owner and the owner's allies only.
    notACustomer,
    // The shop does not sell the item (no item button of its command set has it).
    notSold,
    // None of the player's heroes (objects with an inventory) is within the shop's radius.
    noHeroInRange,
    // The hero has no room for it: no free slot, the stack is full or he owns the permanent item already.
    noRoom,
    // The player has less money than the item costs.
    notEnoughMoney,
};
