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

class TestMapListParser;

// -testMapSelect <name+name,frame;...> and -testMapMove <x,y,frame;...> (Common/TestMap.h): a drag selection and a
// right click on the ground, with the voices the player hears (the owner's playtest of 15/12/2026: two move voices at
// once).
class TestMapSelectAndMoveOrders {
  public:
    TestMapSelectAndMoveOrders(const AsciiString& select,
                               const AsciiString& move,
                               const TestMapListParser& testMapListParser);

    // The orders of this frame.
    void send(UnsignedInt frame) const;

  private:
    AsciiString select;
    AsciiString move;
    const TestMapListParser& testMapListParser;
};
