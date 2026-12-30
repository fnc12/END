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

// The world as one purchase sees it (ItemPurchaseRule): a player, the shop object the player clicked and the item
// (an upgrade) of the button. ItemPurchaseServicesImpl reads and changes the game, ItemPurchaseServicesMock is the
// tests'.
class ItemPurchaseServices {
  public:
    virtual ~ItemPurchaseServices() = default;

    // The shop object exists, is alive and has a ShopBehavior.
    virtual bool isShop() const = 0;

    // The player owns the shop or is its owner's ally.
    virtual bool isCustomer() const = 0;

    // One of the shop's command set buttons is a PURCHASE_ITEM button of the item.
    virtual bool sellsItem() const = 0;

    // The player's object with an inventory closest to the shop within its radius; false when there is none. After
    // true the next calls are about that hero.
    virtual bool findHeroInRange() = 0;

    // What adding the item to the hero's inventory would do.
    virtual InventoryAddResult checkAddItem() const = 0;

    // The item's cost for the player (UpgradeTemplate::calcCostToBuild).
    virtual Int getItemCost() const = 0;

    // The player's money.
    virtual Int getMoney() const = 0;

    // Takes the money from the player.
    virtual void withdrawMoney(Int amount) = 0;

    // Gives the hero one purchase of the item.
    virtual void addItem() = 0;
};
