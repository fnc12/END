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

#include "Common/GameType.h"
#include "GameLogic/ItemPurchaseServices.h"

class Object;
class Player;
class UpgradeTemplate;

// ItemPurchaseServices of the game: the player's purchase of the item at the shop object (MSG_PURCHASE_ITEM).
class ItemPurchaseServicesImpl final : public ItemPurchaseServices {
  public:
    ItemPurchaseServicesImpl(Player& player, ObjectID shopID, const UpgradeTemplate* itemUpgrade);

    bool isShop() const override;
    bool isCustomer() const override;
    bool sellsItem() const override;
    bool findHeroInRange() override;
    InventoryAddResult checkAddItem() const override;
    Int getItemCost() const override;
    Int getMoney() const override;
    void withdrawMoney(Int amount) override;
    void addItem() override;

    // The hero findHeroInRange found; none before or when there was none.
    Object* getHero() const;

  private:
    Player& player;
    Object* shopObject = nullptr;
    const UpgradeTemplate* itemUpgrade = nullptr;
    Object* hero = nullptr;
};
