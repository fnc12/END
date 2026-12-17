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

#include <string>

// GeneralsX @feature fnc12 11/12/2026 A projectile listed by -testMapProjectiles (Common/TestMap.h) as last seen: its
// line's fields and where its target was, kept for its "TEST_MAP projectile_end" line once it is gone.
class TestMapProjectileSighting {
  public:
    UnsignedInt frame = 0;
    std::string templateName;
    UnsignedInt launcher = 0;
    Coord3D position = {0.0f, 0.0f, 0.0f};
    UnsignedInt victim = 0;
    Coord3D target = {0.0f, 0.0f, 0.0f};
    Real targetRadius = 0.0f;
};
