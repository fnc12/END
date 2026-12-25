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

#include <map>
#include <utility>

class TestMapListParser;

// -testMapShots <template;...> (Common/TestMap.h): every shot an object of these templates fires, "TEST_MAP shot
// frame=... object=... slot=..." (the frame its weapon's last shot changed). Read only.
class TestMapShotReport {
  public:
    TestMapShotReport(const AsciiString& shots, const TestMapListParser& testMapListParser);

    // The shots fired since the last frame.
    void print();

  private:
    AsciiString shots;
    const TestMapListParser& testMapListParser;
    // Each listed object's weapon slot's last shot frame, by object id and slot.
    std::map<std::pair<UnsignedInt, Int>, UnsignedInt> lastShotFrames;
};
