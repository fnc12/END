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

// GeneralsX @feature fnc12 15/12/2026 A map file that was found but is in no map list, and why (GameClient/MapCatalog.h):
// left out when the folder was read (MapCache: wrong folder, not a map) or by the list (no name, a name another map of
// the list has, no start positions).

#pragma once

#include "Common/AsciiString.h"

struct MapCatalogRejection {
    AsciiString fileName;
    AsciiString reason;
};
