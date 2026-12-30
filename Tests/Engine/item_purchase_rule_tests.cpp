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

// ItemPurchaseRule (GameLogic/ItemPurchaseRule.h): a hero buys an item at a shop. One test case per function, a
// section per branch; the world is an ItemPurchaseServicesMock and each test asserts its whole call list.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include <string>

#include "GameLogic/ItemPurchaseRule.h"
#include "ItemPurchaseServicesMock.h"

#include <vector>

namespace {
    using Mock = ItemPurchaseServicesMock;
    using Call = Mock::Call;
}  // namespace

TEST_CASE("ItemPurchaseRule", "[purchase]") {
    const ItemPurchaseRule itemPurchaseRule;
    Mock itemPurchaseServices;

    SECTION("the clicked object is no shop: refused before anything else") {
        itemPurchaseServices.shop = false;

        CHECK(itemPurchaseRule.purchase(itemPurchaseServices) == ItemPurchaseResult::noShop);
        const std::vector<Call> expectedCalls = {Mock::IsShopCall{}};
        CHECK(itemPurchaseServices.calls == expectedCalls);
    }
    SECTION("an enemy's shop: refused") {
        itemPurchaseServices.customer = false;

        CHECK(itemPurchaseRule.purchase(itemPurchaseServices) == ItemPurchaseResult::notACustomer);
        const std::vector<Call> expectedCalls = {Mock::IsShopCall{}, Mock::IsCustomerCall{}};
        CHECK(itemPurchaseServices.calls == expectedCalls);
    }
    SECTION("the shop does not sell the item: refused") {
        itemPurchaseServices.sold = false;

        CHECK(itemPurchaseRule.purchase(itemPurchaseServices) == ItemPurchaseResult::notSold);
        const std::vector<Call> expectedCalls = {Mock::IsShopCall{}, Mock::IsCustomerCall{}, Mock::SellsItemCall{}};
        CHECK(itemPurchaseServices.calls == expectedCalls);
    }
    SECTION("no hero of the player within the shop's radius: refused, no money taken") {
        itemPurchaseServices.heroInRange = false;

        CHECK(itemPurchaseRule.purchase(itemPurchaseServices) == ItemPurchaseResult::noHeroInRange);
        const std::vector<Call> expectedCalls = {Mock::IsShopCall{},
                                                 Mock::IsCustomerCall{},
                                                 Mock::SellsItemCall{},
                                                 Mock::FindHeroInRangeCall{}};
        CHECK(itemPurchaseServices.calls == expectedCalls);
    }
    SECTION("no free slot: refused") {
        itemPurchaseServices.addResult = InventoryAddResult::noFreeSlot;

        CHECK(itemPurchaseRule.purchase(itemPurchaseServices) == ItemPurchaseResult::noRoom);
        const std::vector<Call> expectedCalls = {Mock::IsShopCall{},
                                                 Mock::IsCustomerCall{},
                                                 Mock::SellsItemCall{},
                                                 Mock::FindHeroInRangeCall{},
                                                 Mock::CheckAddItemCall{}};
        CHECK(itemPurchaseServices.calls == expectedCalls);
    }
    SECTION("a full stack: refused") {
        itemPurchaseServices.addResult = InventoryAddResult::stackFull;

        CHECK(itemPurchaseRule.purchase(itemPurchaseServices) == ItemPurchaseResult::noRoom);
        const std::vector<Call> expectedCalls = {Mock::IsShopCall{},
                                                 Mock::IsCustomerCall{},
                                                 Mock::SellsItemCall{},
                                                 Mock::FindHeroInRangeCall{},
                                                 Mock::CheckAddItemCall{}};
        CHECK(itemPurchaseServices.calls == expectedCalls);
    }
    SECTION("a permanent item the hero owns already: refused") {
        itemPurchaseServices.addResult = InventoryAddResult::alreadyOwned;

        CHECK(itemPurchaseRule.purchase(itemPurchaseServices) == ItemPurchaseResult::noRoom);
        const std::vector<Call> expectedCalls = {Mock::IsShopCall{},
                                                 Mock::IsCustomerCall{},
                                                 Mock::SellsItemCall{},
                                                 Mock::FindHeroInRangeCall{},
                                                 Mock::CheckAddItemCall{}};
        CHECK(itemPurchaseServices.calls == expectedCalls);
    }
    SECTION("less money than the cost: refused, nothing taken") {
        itemPurchaseServices.money = 149;

        CHECK(itemPurchaseRule.purchase(itemPurchaseServices) == ItemPurchaseResult::notEnoughMoney);
        const std::vector<Call> expectedCalls = {Mock::IsShopCall{},
                                                 Mock::IsCustomerCall{},
                                                 Mock::SellsItemCall{},
                                                 Mock::FindHeroInRangeCall{},
                                                 Mock::CheckAddItemCall{},
                                                 Mock::GetItemCostCall{},
                                                 Mock::GetMoneyCall{}};
        CHECK(itemPurchaseServices.calls == expectedCalls);
    }
    SECTION("exactly the money: bought, the cost taken and then the item given") {
        itemPurchaseServices.money = 150;

        CHECK(itemPurchaseRule.purchase(itemPurchaseServices) == ItemPurchaseResult::bought);
        const std::vector<Call> expectedCalls = {Mock::IsShopCall{},
                                                 Mock::IsCustomerCall{},
                                                 Mock::SellsItemCall{},
                                                 Mock::FindHeroInRangeCall{},
                                                 Mock::CheckAddItemCall{},
                                                 Mock::GetItemCostCall{},
                                                 Mock::GetMoneyCall{},
                                                 Mock::WithdrawMoneyCall{.amount = 150},
                                                 Mock::AddItemCall{}};
        CHECK(itemPurchaseServices.calls == expectedCalls);
    }
    SECTION("a second charge of an item the hero holds: bought onto the stack") {
        itemPurchaseServices.addResult = InventoryAddResult::stacked;

        CHECK(itemPurchaseRule.purchase(itemPurchaseServices) == ItemPurchaseResult::bought);
        const std::vector<Call> expectedCalls = {Mock::IsShopCall{},
                                                 Mock::IsCustomerCall{},
                                                 Mock::SellsItemCall{},
                                                 Mock::FindHeroInRangeCall{},
                                                 Mock::CheckAddItemCall{},
                                                 Mock::GetItemCostCall{},
                                                 Mock::GetMoneyCall{},
                                                 Mock::WithdrawMoneyCall{.amount = 150},
                                                 Mock::AddItemCall{}};
        CHECK(itemPurchaseServices.calls == expectedCalls);
    }
}

TEST_CASE("ItemPurchaseRule", "[getResultName]") {
    const ItemPurchaseRule itemPurchaseRule;

    SECTION("each result: its enumerator's name") {
        CHECK(std::string(itemPurchaseRule.getResultName(ItemPurchaseResult::bought)) == "bought");
        CHECK(std::string(itemPurchaseRule.getResultName(ItemPurchaseResult::noShop)) == "noShop");
        CHECK(std::string(itemPurchaseRule.getResultName(ItemPurchaseResult::notACustomer)) == "notACustomer");
        CHECK(std::string(itemPurchaseRule.getResultName(ItemPurchaseResult::notSold)) == "notSold");
        CHECK(std::string(itemPurchaseRule.getResultName(ItemPurchaseResult::noHeroInRange)) == "noHeroInRange");
        CHECK(std::string(itemPurchaseRule.getResultName(ItemPurchaseResult::noRoom)) == "noRoom");
        CHECK(std::string(itemPurchaseRule.getResultName(ItemPurchaseResult::notEnoughMoney)) == "notEnoughMoney");
    }
    SECTION("a value no enumerator has: unknown") {
        CHECK(std::string(itemPurchaseRule.getResultName(static_cast<ItemPurchaseResult>(100))) == "unknown");
    }
}
