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

// CashBountyTextRule (GameLogic/CashBountyTextRule.h): who sees a cash bounty's floating text. One test case per
// function, a section per branch; the players are distinct fake addresses (the rule only compares them).
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "GameLogic/CashBountyTextRule.h"

#include <cstdint>

namespace {
    const Player& fakePlayer(std::uintptr_t address) {
        return *reinterpret_cast<const Player*>(address);
    }
}  // namespace

TEST_CASE("CashBountyTextRule", "[isShownTo]") {
    const Player& receiver = fakePlayer(0x1000);
    const Player& otherPlayer = fakePlayer(0x2000);

    SECTION("EA's way (not receiver only): every viewer, the receiver too") {
        CHECK(CashBountyTextRule::isShownTo(false, receiver, otherPlayer));
        CHECK(CashBountyTextRule::isShownTo(false, receiver, receiver));
    }
    SECTION("receiver only: the receiver") {
        CHECK(CashBountyTextRule::isShownTo(true, receiver, receiver));
    }
    SECTION("receiver only: no other viewer") {
        CHECK_FALSE(CashBountyTextRule::isShownTo(true, receiver, otherPlayer));
    }
}
