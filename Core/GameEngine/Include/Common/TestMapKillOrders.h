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

#include <string_view>

class TestMapListParser;

// -testMapKill <name,DEATH_TYPE,frame;...> (Common/TestMap.h): at that frame the named object (or, when no object has
// that name, the first object of the template of that name) killed as a script's kill is (Object::kill), with the
// death type named.
class TestMapKillOrders {
  public:
    TestMapKillOrders(const AsciiString& kill, const TestMapListParser& testMapListParser);

    // The kills of this frame.
    void send(UnsignedInt frame) const;

    // The DeathType of the name (TheDeathNames), DEATH_NUM_TYPES for none.
    Int deathTypeOf(std::string_view deathName) const;

  private:
    AsciiString kill;
    const TestMapListParser& testMapListParser;
};
