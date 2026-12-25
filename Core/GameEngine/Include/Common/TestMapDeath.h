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

// One death of a -testMapDeathLog line (Common/TestMapDeathLog.h): what died, whose it was, who killed it and where.
struct TestMapDeath {
    UnsignedInt frame = 0;
    UnsignedInt victimID = 0;
    std::string victimTemplate;
    std::string ownerName;  // the dying object's player (TestMapPlayerName), "-" for none
    UnsignedInt killerID = 0;  // the damage's source object, 0 for none
    std::string killerTemplate;  // "-" when the source object is none or gone
    Real x = 0.0f;
    Real y = 0.0f;
};
