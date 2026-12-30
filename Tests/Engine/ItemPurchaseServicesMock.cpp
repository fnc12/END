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

#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "ItemPurchaseServicesMock.h"

#include <array>

bool ItemPurchaseServicesMock::isShop() const {
    this->calls.push_back(IsShopCall{});
    return this->shop;
}

bool ItemPurchaseServicesMock::isCustomer() const {
    this->calls.push_back(IsCustomerCall{});
    return this->customer;
}

bool ItemPurchaseServicesMock::sellsItem() const {
    this->calls.push_back(SellsItemCall{});
    return this->sold;
}

bool ItemPurchaseServicesMock::findHeroInRange() {
    this->calls.push_back(FindHeroInRangeCall{});
    return this->heroInRange;
}

InventoryAddResult ItemPurchaseServicesMock::checkAddItem() const {
    this->calls.push_back(CheckAddItemCall{});
    return this->addResult;
}

Int ItemPurchaseServicesMock::getItemCost() const {
    this->calls.push_back(GetItemCostCall{});
    return this->itemCost;
}

Int ItemPurchaseServicesMock::getMoney() const {
    this->calls.push_back(GetMoneyCall{});
    return this->money;
}

void ItemPurchaseServicesMock::withdrawMoney(Int amount) {
    this->calls.push_back(WithdrawMoneyCall{.amount = amount});
}

void ItemPurchaseServicesMock::addItem() {
    this->calls.push_back(AddItemCall{});
}

std::ostream& operator<<(std::ostream& stream, const ItemPurchaseServicesMock::Call& call) {
    // In the order of ItemPurchaseServicesMock::Call's alternatives.
    const std::array<const char*, std::variant_size_v<ItemPurchaseServicesMock::Call>> names = {
        "IsShopCall",
        "IsCustomerCall",
        "SellsItemCall",
        "FindHeroInRangeCall",
        "CheckAddItemCall",
        "GetItemCostCall",
        "GetMoneyCall",
        "WithdrawMoneyCall",
        "AddItemCall",
    };
    return stream << names.at(call.index());
}
