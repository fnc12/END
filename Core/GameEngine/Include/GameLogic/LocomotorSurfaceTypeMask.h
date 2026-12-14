/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

// GeneralsX @refactor fnc12 14/12/2026 The set of surfaces a locomotor can move on, in its own header (one type per
// file, `using` instead of `typedef`), so the pathfinder's small types need not include LocomotorSet.h. The same type as
// before: Generals' and Zero Hour's LocomotorSet.h include it.
using LocomotorSurfaceTypeMask = Int;
