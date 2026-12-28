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

#include "Common/AsciiString.h"

class TestMapListParser;

// -testMapPurchaseScience <science,frame;...> (Common/TestMap.h): at that frame the local player buys the general's
// power as the general's powers window's button does (MSG_PURCHASE_SCIENCE through the message stream, which the logic
// hands to Player::attemptToPurchaseScience), "TEST_MAP purchase_science frame=... science=... points=... capable=..."
// with the player's general's points and whether the player could buy it then (Player::isCapableOfPurchasingScience).
// Sent even when it could not: the logic must refuse it too. The general's line after the last frame
// (Common/TestMapGameStateReport.h) says what the player has.
class TestMapPurchaseScienceOrders {
  public:
    TestMapPurchaseScienceOrders(const AsciiString& purchaseScience, const TestMapListParser& testMapListParser);

    // The purchases of this frame.
    void send(UnsignedInt frame) const;

  private:
    AsciiString purchaseScience;
    const TestMapListParser& testMapListParser;
};
