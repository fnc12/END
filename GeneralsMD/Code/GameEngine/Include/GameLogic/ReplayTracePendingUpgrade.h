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

#include "Common/GameType.h"

#include <string>

// GeneralsX @feature fnc12 03/12/2026 An upgrade given to an object before the replay trace wrote the object's
// row (veterancy given as a factory makes a unit, before it is placed): written right after that row
// (GameLogic/ReplayTrace.h).
struct ReplayTracePendingUpgrade {
    ObjectID objectID = INVALID_ID;

    UnsignedInt frame = 0;

    std::string upgrade;
};
