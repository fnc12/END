/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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
#include "GameLogic/WeaponSet.h"

#include <string_view>

class Object;
class TestMapListParser;

// -testMapAttack <name,target,frame[,force];...> and -testMapAttackGround <name,x,y,frame;...> (Common/TestMap.h): at
// those frames the local player's attack orders sent as a click sends them. The orders are sent even when the cursor
// would refuse them (what a modified client or a stale message could send), so a check can see that the logic refuses
// them too; can_attack= says what the cursor shows.
class TestMapAttackOrders {
  public:
    TestMapAttackOrders(const AsciiString& attack,
                        const AsciiString& attackGround,
                        const TestMapListParser& testMapListParser);

    // The orders of this frame.
    void send(UnsignedInt frame) const;

    // What the cursor shows for an attack (WeaponSet's CanAttackResult).
    std::string_view canAttackName(CanAttackResult canAttackResult) const;

  private:
    // The local player selects the object as a click does.
    void selectForOrder(const Object& object) const;

    AsciiString attack;
    AsciiString attackGround;
    const TestMapListParser& testMapListParser;
};
