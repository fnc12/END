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

// -testMapObject (Common/TestMap.h): what the game made of one template after the
// map's map.ini: found or not, its values, how many there are, and who can build it (command sets
// with a UNIT_BUILD or DOZER_CONSTRUCT button for it, by the templates that use them). Read only.
class TestMapObjectReport {
  public:
    void print(const AsciiString& name) const;
};
