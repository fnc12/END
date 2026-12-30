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

#include "GameLogic/ItemPurchaseServicesImpl.h"

#include "Common/Money.h"
#include "Common/Player.h"
#include "Common/Upgrade.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Module/InventoryBehavior.h"
#include "GameLogic/Module/ShopBehavior.h"
#include "GameLogic/Object.h"
#include "GameLogic/PartitionManager.h"

ItemPurchaseServicesImpl::ItemPurchaseServicesImpl(Player& player,
                                                   ObjectID shopID,
                                                   const UpgradeTemplate* itemUpgrade) :
    player(player), shopObject(TheGameLogic->findObjectByID(shopID)), itemUpgrade(itemUpgrade) {}

bool ItemPurchaseServicesImpl::isShop() const {
    return this->shopObject != nullptr && !this->shopObject->isEffectivelyDead() &&
           this->shopObject->getShop() != nullptr;
}

bool ItemPurchaseServicesImpl::isCustomer() const {
    return this->shopObject->getShop()->sellsTo(this->player);
}

bool ItemPurchaseServicesImpl::sellsItem() const {
    return this->itemUpgrade != nullptr && this->shopObject->getShop()->sells(*this->itemUpgrade);
}

bool ItemPurchaseServicesImpl::findHeroInRange() {
    // The player's live object with an inventory nearest to the shop, the first of the object list on a tie: the same
    // in every player's game.
    const Real radius = this->shopObject->getShop()->getRadius();
    Real nearestDistanceSquared = radius * radius;
    this->hero = nullptr;
    for (Object* object = TheGameLogic->getFirstObject(); object != nullptr; object = object->getNextObject()) {
        if (object->getInventory() == nullptr || object->getControllingPlayer() != &this->player ||
            object->isEffectivelyDead()) {
            continue;
        }
        const Real distanceSquared = ThePartitionManager->getDistanceSquared(this->shopObject, object, FROM_CENTER_2D);
        if (distanceSquared <= nearestDistanceSquared &&
            (this->hero == nullptr || distanceSquared < nearestDistanceSquared)) {
            this->hero = object;
            nearestDistanceSquared = distanceSquared;
        }
    }
    return this->hero != nullptr;
}

InventoryAddResult ItemPurchaseServicesImpl::checkAddItem() const {
    return this->hero->getInventory()->checkAddItem(*this->itemUpgrade);
}

Int ItemPurchaseServicesImpl::getItemCost() const {
    return this->itemUpgrade->calcCostToBuild(&this->player);
}

Int ItemPurchaseServicesImpl::getMoney() const {
    return static_cast<Int>(this->player.getMoney()->countMoney());
}

void ItemPurchaseServicesImpl::withdrawMoney(Int amount) {
    this->player.getMoney()->withdraw(static_cast<UnsignedInt>(amount));
}

void ItemPurchaseServicesImpl::addItem() {
    this->hero->getInventory()->addItem(*this->itemUpgrade);
}

Object* ItemPurchaseServicesImpl::getHero() const {
    return this->hero;
}
