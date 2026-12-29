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

#include "Common/MapAudioServicesImpl.h"

#include "Common/AudioSettings.h"
#include "Common/FileSystem.h"
#include "Common/GameAudio.h"
#include "Common/MapAudioEventInfo.h"

#include <format>

MapAudioServicesImpl::MapAudioServicesImpl(FileSystem& fileSystem, AudioManager& audioManager) :
    fileSystem(fileSystem), audioManager(audioManager) {}

bool MapAudioServicesImpl::hasAudioEvent(std::string_view eventName) const {
    return this->audioManager.findAudioEventInfo(AsciiString(eventName.data(), int(eventName.size()))) != nullptr;
}

std::string MapAudioServicesImpl::soundFilePath(std::string_view soundName) const {
    const AudioSettings* audioSettings = this->audioManager.getAudioSettings();
    return std::format("{}{}.{}",
                       this->folderPath(audioSettings->m_soundsFolder),
                       soundName,
                       audioSettings->m_soundsExtension.str());
}

std::string MapAudioServicesImpl::musicFilePath(std::string_view musicFileName) const {
    return std::format("{}{}", this->folderPath(this->audioManager.getAudioSettings()->m_musicFolder), musicFileName);
}

bool MapAudioServicesImpl::mountFile(const std::string& path, const std::vector<char>& bytes) {
    return this->fileSystem.mountMapFile(path, bytes);
}

void MapAudioServicesImpl::addSoundEvent(std::string_view eventName, std::string_view soundName) {
    MapAudioEventInfo* mapAudioEventInfo = newInstance(MapAudioEventInfo);
    if (const AudioEventInfo* defaultInfo = this->audioManager.findAudioEventInfo("DefaultSoundEffect")) {
        static_cast<AudioEventInfo&>(*mapAudioEventInfo) = *defaultInfo;
    }
    mapAudioEventInfo->m_audioName = AsciiString(eventName.data(), int(eventName.size()));
    mapAudioEventInfo->m_soundType = AT_SoundEffect;
    mapAudioEventInfo->m_sounds = {AsciiString(soundName.data(), int(soundName.size()))};
    mapAudioEventInfo->m_soundsMorning.clear();
    mapAudioEventInfo->m_soundsEvening.clear();
    mapAudioEventInfo->m_soundsNight.clear();
    mapAudioEventInfo->m_attackSounds.clear();
    mapAudioEventInfo->m_decaySounds.clear();
    // The default event is a sound of the local player's interface; a map's sound is the map's, heard by everyone,
    // and placed in the world when it is played at a place.
    mapAudioEventInfo->m_type = ST_WORLD | ST_EVERYONE;
    // The audio manager owns it from here and deletes it with the level's other events.
    this->audioManager.addAudioEventInfo(mapAudioEventInfo);
}

void MapAudioServicesImpl::addMusicEvent(std::string_view eventName, std::string_view musicFileName) {
    MapAudioEventInfo* mapAudioEventInfo = newInstance(MapAudioEventInfo);
    if (const AudioEventInfo* defaultInfo = this->audioManager.findAudioEventInfo("DefaultMusicTrack")) {
        static_cast<AudioEventInfo&>(*mapAudioEventInfo) = *defaultInfo;
    }
    mapAudioEventInfo->m_audioName = AsciiString(eventName.data(), int(eventName.size()));
    mapAudioEventInfo->m_soundType = AT_Music;
    mapAudioEventInfo->m_filename = AsciiString(musicFileName.data(), int(musicFileName.size()));
    // Not one of the game's tracks (AudioManager::addTrackName): the shell's and the skirmish's music never pick it;
    // the map plays it by its name.
    this->audioManager.addAudioEventInfo(mapAudioEventInfo);
}

std::string MapAudioServicesImpl::folderPath(const AsciiString& kindFolder) const {
    return std::format("{}\\{}\\", this->audioManager.getAudioSettings()->m_audioRoot.str(), kindFolder.str());
}
