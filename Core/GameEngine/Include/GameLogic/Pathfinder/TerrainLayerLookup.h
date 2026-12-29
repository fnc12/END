/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**	Copyright 2026 fnc12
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
#include "Lib/BaseType.h"

// The terrain layer (the ground, a bridge, the wall) a destination is on, as the pathfinder's queries ask it. The
// engine's answer is TerrainLogic's: TerrainLayerLookupImpl.
class TerrainLayerLookup {
  public:
    virtual ~TerrainLayerLookup() = default;

    /// The layer nearest the destination's height there (TerrainLogic::getLayerForDestination).
    virtual PathfindLayerEnum getLayerForDestination(const Coord3D& destination) = 0;
};
