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

// GeneralsX @feature fnc12 08/12/2026 The kind of process the terrain textures are made in, for their size
// (Common/TerrainTextureSize.h): how much memory the process can give them.

#pragma once

enum class TerrainTextureProcess {
    // A 64-bit desktop process: as much address space as the textures want.
    Desktop64Bit,

    // A 32-bit desktop process (the Windows build): 2 GB of address space, 4 GB when large address aware,
    // shared with everything else the game holds.
    Desktop32Bit,

    // A phone or a tablet (iOS, iPadOS): the system ends a game that takes too much memory.
    Mobile,
};
