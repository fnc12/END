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

#include "GameLogic/ItemPurchaseServices.h"

#include <ostream>
#include <variant>
#include <vector>

// ItemPurchaseServices for the tests: records every call in `calls`; each answer is its public field.
class ItemPurchaseServicesMock final : public ItemPurchaseServices {
  public:
    struct IsShopCall {
        bool operator==(const IsShopCall&) const = default;
    };

    struct IsCustomerCall {
        bool operator==(const IsCustomerCall&) const = default;
    };

    struct SellsItemCall {
        bool operator==(const SellsItemCall&) const = default;
    };

    struct FindHeroInRangeCall {
        bool operator==(const FindHeroInRangeCall&) const = default;
    };

    struct CheckAddItemCall {
        bool operator==(const CheckAddItemCall&) const = default;
    };

    struct GetItemCostCall {
        bool operator==(const GetItemCostCall&) const = default;
    };

    struct GetMoneyCall {
        bool operator==(const GetMoneyCall&) const = default;
    };

    struct WithdrawMoneyCall {
        Int amount = 0;

        bool operator==(const WithdrawMoneyCall&) const = default;
    };

    struct AddItemCall {
        bool operator==(const AddItemCall&) const = default;
    };

    using Call = std::variant<IsShopCall,
                              IsCustomerCall,
                              SellsItemCall,
                              FindHeroInRangeCall,
                              CheckAddItemCall,
                              GetItemCostCall,
                              GetMoneyCall,
                              WithdrawMoneyCall,
                              AddItemCall>;

    // The calls in the order they were made; the getters are const (as the interface's), the record is not.
    mutable std::vector<Call> calls;

    // An allied shop that sells the item, a hero in range with a free slot and money for it, unless a test says
    // otherwise.
    bool shop = true;
    bool customer = true;
    bool sold = true;
    bool heroInRange = true;
    InventoryAddResult addResult = InventoryAddResult::addedToFreeSlot;
    Int itemCost = 150;
    Int money = 1000;

    bool isShop() const override;
    bool isCustomer() const override;
    bool sellsItem() const override;
    bool findHeroInRange() override;
    InventoryAddResult checkAddItem() const override;
    Int getItemCost() const override;
    Int getMoney() const override;
    void withdrawMoney(Int amount) override;
    void addItem() override;
};

// A call by its name ("GetMoneyCall"), so a failed check of the call list prints it.
std::ostream& operator<<(std::ostream& stream, const ItemPurchaseServicesMock::Call& call);
