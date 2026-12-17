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

// GeneralsX @feature fnc12 01/12/2026 Bits of the map contents mask of the game options (M=<mask><path>,
// GameInfo::getMapContentsMask) that are ours. The engine's own bits stay where they were written
// (1 map, 2 preview, 4 map.ini, 8 map.str, 16 solo.ini, 32 assetusage.txt, 64 readme.txt).
struct MapContentsMask {
    // The map is an END map file (<name>.endmap, docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md 7.7):
    // the options' map path names the map's folder, this bit says which file it holds, and the file
    // is the only one transferred. Builds without it see a map they do not have.
    static constexpr Int endMap = 0x80;
};
