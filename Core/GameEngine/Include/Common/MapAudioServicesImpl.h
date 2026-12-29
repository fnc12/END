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

#include "Common/MapAudioServices.h"

class AudioManager;
class FileSystem;

// MapAudioServices of the game: its file system and audio manager.
class MapAudioServicesImpl final : public MapAudioServices {
  public:
    MapAudioServicesImpl(FileSystem& fileSystem, AudioManager& audioManager);

    bool hasAudioEvent(std::string_view eventName) const override;
    std::string soundFilePath(std::string_view soundName) const override;
    std::string musicFilePath(std::string_view musicFileName) const override;
    bool mountFile(const std::string& path, const std::vector<char>& bytes) override;
    void addSoundEvent(std::string_view eventName, std::string_view soundName) override;
    void addMusicEvent(std::string_view eventName, std::string_view musicFileName) override;

  private:
    // The audio root and the folder of a kind, as AudioEventRTS::generateFilenamePrefix puts them together.
    std::string folderPath(const AsciiString& kindFolder) const;

    FileSystem& fileSystem;
    AudioManager& audioManager;
};
