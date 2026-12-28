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
#include "Common/GameCommon.h"

#include <optional>
#include <string_view>

class Object;
class TestMapListParser;

// -testMapGuard <name,x,y,frame[,mode];...> (Common/TestMap.h): at those frames the local player orders the named
// object to guard the position x,y as the guard button and a click on the ground do (MSG_DO_GUARD_POSITION), in the
// guard mode: normal (the default), without_pursuit or flying_only.
class TestMapGuardOrders {
  public:
    TestMapGuardOrders(const AsciiString& guard, const TestMapListParser& testMapListParser);

    // The orders of this frame.
    void send(UnsignedInt frame) const;

  private:
    // The guard mode of the order's fifth field, none when the text is no mode.
    std::optional<GuardMode> guardModeNamed(std::string_view name) const;

    // The local player selects the object as a click does.
    void selectForOrder(const Object& object) const;

    AsciiString guard;
    const TestMapListParser& testMapListParser;
};
