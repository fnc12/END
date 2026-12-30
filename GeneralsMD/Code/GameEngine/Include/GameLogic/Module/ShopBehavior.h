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

#include "GameLogic/Module/BehaviorModule.h"

class Object;
class Player;
class UpgradeTemplate;

class ShopBehaviorModuleData : public BehaviorModuleData {
  public:
    static void buildFieldParse(MultiIniFieldParse& fieldParse);

    // How near the shop a hero must be to get what the player buys (from the shop's centre, on the ground).
    Real radius = 250.0f;
};

// A shop of items for heroes (InventoryBehavior, END-CORRIDORS-PLAN-ru.md iteration 2), as in Warcraft 3: its command
// set's PURCHASE_ITEM buttons are the items it sells, to its owner and the owner's allies (MSG_PURCHASE_ITEM,
// ItemPurchaseRule); a player who is not the owner sees only those buttons when he selects the shop.
class ShopBehavior : public BehaviorModule {

    MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE(ShopBehavior, "ShopBehavior")
    MAKE_STANDARD_MODULE_MACRO_WITH_MODULE_DATA(ShopBehavior, ShopBehaviorModuleData)

  public:
    ShopBehavior(Thing* thing, const ModuleData* moduleData);
    // virtual destructor prototype provided by memory pool object

    ShopBehavior* getShopBehavior() override;

    Real getRadius() const;

    // Whether the player may buy here: the shop's owner or the owner's ally.
    bool sellsTo(const Player& player) const;

    // Whether one of the shop's command set buttons is a PURCHASE_ITEM button of the upgrade.
    bool sells(const UpgradeTemplate& upgrade) const;
};
