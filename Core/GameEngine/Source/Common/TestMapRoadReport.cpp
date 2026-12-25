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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/TestMapRoadReport.h"

#include "GameClient/TerrainVisual.h"

#include <format>
#include <iostream>

void TestMapRoadReport::print(UnsignedInt frame) {
    Int segments = 0;
    Int misplaced = 0;
    Real farthest = 0.0f;
    if (TheTerrainVisual == nullptr || !TheTerrainVisual->getMisplacedRoadSegments(&segments, &misplaced, &farthest)) {
        return;
    }
    if (segments == this->printedRoadSegments && misplaced == this->printedMisplacedRoadSegments) {
        return;
    }
    this->printedRoadSegments = segments;
    this->printedMisplacedRoadSegments = misplaced;
    std::cerr << std::format("TEST_MAP roads frame={:d} segments={:d} misplaced={:d} farthest={:.0f}\n",
                             frame,
                             segments,
                             misplaced,
                             farthest);
}
