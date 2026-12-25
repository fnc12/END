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

class CommandButton;
class Object;
class TestMapCanMakeName;
class TestMapListParser;
struct Coord2D;

// -testMapBuild <name,button,frame;...> (Common/TestMap.h): at each frame the local player's orders sent as a click on
// a build button sends them: a unit, a structure a dozer builds where a click puts it, or a player upgrade's research.
class TestMapBuildOrders {
  public:
    TestMapBuildOrders(const AsciiString& build,
                       const TestMapListParser& testMapListParser,
                       const TestMapCanMakeName& testMapCanMakeName);

    // The orders of this frame.
    void send(UnsignedInt frame) const;

  private:
    // "dozer,button,frame,x,y": a structure built where a click puts it.
    void
    sendConstructionOrder(UnsignedInt frame, Object* dozer, const CommandButton* button, const Coord2D& where) const;
    // "producer,button,frame" of a player upgrade's button: its research queued as a click queues it.
    void sendUpgradeOrder(UnsignedInt frame, Object& producer, const CommandButton& upgradeButton) const;

    AsciiString build;
    const TestMapListParser& testMapListParser;
    const TestMapCanMakeName& testMapCanMakeName;
};
