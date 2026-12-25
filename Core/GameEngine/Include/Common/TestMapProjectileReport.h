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
#include "Common/TestMapProjectileSighting.h"

#include <map>

class TestMapListParser;

// -testMapProjectiles <template;...> (Common/TestMap.h): every object of these templates (projectiles), after each
// logic frame, "TEST_MAP projectile ...", and when it is gone, "TEST_MAP projectile_end ..." with the same fields as last
// seen and the distance from there to the target's edge. Read only.
class TestMapProjectileReport {
  public:
    TestMapProjectileReport(const AsciiString& projectiles, const TestMapListParser& testMapListParser);

    // Where each listed projectile is, and where each one that is gone ended.
    void print(UnsignedInt frame);

  private:
    AsciiString projectiles;
    const TestMapListParser& testMapListParser;
    // The listed projectiles seen at the previous logic frame, by object id.
    std::map<UnsignedInt, TestMapProjectileSighting> projectileSightings;
};
