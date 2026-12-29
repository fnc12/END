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

#include "Common/AudioEventInfo.h"

// The audio event of a map's own audio file (MapAudioEvents): an AudioEventInfo the audio manager deletes with the
// level's other events when the game ends (AudioManager::removeLevelSpecificAudioEventInfos, from its reset), so the
// next map never has it. Nothing else differs from an event of the game's INI files.
class MapAudioEventInfo : public AudioEventInfo {
    MEMORY_POOL_GLUE_WITH_EXPLICIT_CREATE(MapAudioEventInfo, "MapAudioEventInfo", 16, 16)

  public:
    MapAudioEventInfo();

    Bool isLevelSpecific() const override;
};
