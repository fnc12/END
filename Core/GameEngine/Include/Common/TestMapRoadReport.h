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

#include "Lib/BaseType.h"

// -testMapRoads (Common/TestMap.h): whenever they change, how many road segments the terrain draws and how many have a
// part drawn farther than twice their width from the stretch between their ends, "TEST_MAP roads ...".
class TestMapRoadReport {
  public:
    // The counts of this frame, when they changed.
    void print(UnsignedInt frame);

  private:
    // The counts last printed (-1: none yet).
    Int printedRoadSegments = -1;
    Int printedMisplacedRoadSegments = -1;
};
