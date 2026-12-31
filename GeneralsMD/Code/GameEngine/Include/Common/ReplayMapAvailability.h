/*
**	Command & Conquer Generals Zero Hour(tm)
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

#include "Common/Recorder.h"

struct MapMetaData;

// Whether a replay can be played on this device as far as its map goes: a replay that carries its map (GENMAP) or
// starts from a save (GENSAV, the save holds the map) always has it; any other replay needs its map in the map cache.
// The Load Replay menu shows a replay without its map in red and refuses it ("the map was not found on this device").
class ReplayMapAvailability {
  public:
    bool hasMap(const RecorderClass::ReplayHeader& header, const MapMetaData* mapOnDevice) const;
};
