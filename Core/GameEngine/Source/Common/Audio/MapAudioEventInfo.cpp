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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/MapAudioEventInfo.h"

// AudioEventInfo has no constructor: every field gets a value here, the ones an event of the INI files without the
// field has (Volume 100, no shifts, no delay, no limit, played once, at normal priority, heard by everyone),
// before MapAudioEvents copies the game's default event over them.
MapAudioEventInfo::MapAudioEventInfo() {
    this->m_volume = 1.0f;
    this->m_volumeShift = 0.0f;
    this->m_minVolume = 0.0f;
    this->m_pitchShiftMin = 1.0f;
    this->m_pitchShiftMax = 1.0f;
    this->m_delayMin = 0;
    this->m_delayMax = 0;
    this->m_limit = 0;
    this->m_loopCount = 1;
    this->m_priority = AP_NORMAL;
    this->m_type = ST_WORLD | ST_EVERYONE;
    this->m_control = 0;
    this->m_lowPassFreq = 0.0f;
    this->m_minDistance = 0.0f;
    this->m_maxDistance = 0.0f;
    this->m_soundType = AT_SoundEffect;
}

MapAudioEventInfo::~MapAudioEventInfo() {}

Bool MapAudioEventInfo::isLevelSpecific() const {
    return true;
}
