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

#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "MapAudioServicesMock.h"

bool MapAudioServicesMock::hasAudioEvent(std::string_view eventName) const {
    this->calls.push_back(HasAudioEventCall{std::string(eventName)});
    return this->gameEvents.contains(std::string(eventName));
}

std::string MapAudioServicesMock::soundFilePath(std::string_view soundName) const {
    this->calls.push_back(SoundFilePathCall{std::string(soundName)});
    return "Sounds\\" + std::string(soundName) + ".wav";
}

std::string MapAudioServicesMock::musicFilePath(std::string_view musicFileName) const {
    this->calls.push_back(MusicFilePathCall{std::string(musicFileName)});
    return "Tracks\\" + std::string(musicFileName);
}

bool MapAudioServicesMock::mountFile(const std::string& path, const std::vector<char>& bytes) {
    this->calls.push_back(MountFileCall{path, bytes});
    return !this->gameFiles.contains(path);
}

void MapAudioServicesMock::addSoundEvent(std::string_view eventName, std::string_view soundName) {
    this->calls.push_back(AddSoundEventCall{std::string(eventName), std::string(soundName)});
}

void MapAudioServicesMock::addMusicEvent(std::string_view eventName, std::string_view musicFileName) {
    this->calls.push_back(AddMusicEventCall{std::string(eventName), std::string(musicFileName)});
}
