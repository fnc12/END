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

#include <string>
#include <string_view>
#include <vector>

// What MapAudioEvents needs of the game to make a map's audio files its audio events: the file system and the audio
// manager (MapAudioServicesImpl), so it is tested without either (MapAudioServicesMock).
class MapAudioServices {
  public:
    virtual ~MapAudioServices() = default;

    // Whether the audio manager has an event of that name already (one of the game's INI files).
    virtual bool hasAudioEvent(std::string_view eventName) const = 0;

    // The path the audio manager opens the file of a sound event by, a sound name of its Sounds list
    // ("EndMap\BurtonRespawn" -> "Data\Audio\Sounds\EndMap\BurtonRespawn.wav"; AudioEventRTS::generateFilename).
    virtual std::string soundFilePath(std::string_view soundName) const = 0;

    // The path the audio manager opens the file of a music track by, its Filename ("EndMap\Salsa.mp3" ->
    // "Data\Audio\Tracks\EndMap\Salsa.mp3").
    virtual std::string musicFilePath(std::string_view musicFileName) const = 0;

    // The bytes become the file of that path until the map is done with (FileSystem::mountMapFile); false, nothing
    // mounted, when the game has a file of that path.
    virtual bool mountFile(const std::string& path, const std::vector<char>& bytes) = 0;

    // A sound effect event of that name playing the sound (a name its Sounds list takes), the game's default sound
    // event's values otherwise, heard by everyone, in the world when it is given a place.
    virtual void addSoundEvent(std::string_view eventName, std::string_view soundName) = 0;

    // A music track event of that name playing the file (its Filename), the game's default track's values otherwise.
    virtual void addMusicEvent(std::string_view eventName, std::string_view musicFileName) = 0;
};
