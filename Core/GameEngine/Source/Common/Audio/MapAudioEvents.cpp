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

#include "Common/MapAudioEvents.h"

#include "Common/MapAudioServices.h"

#include "end_map/map_audio_file_name.h"
#include "end_map/map_file_row.h"

#include <format>
#include <iostream>
#include <string>

MapAudioEvents::MapAudioEvents(MapAudioServices& mapAudioServices) : mapAudioServices(mapAudioServices) {}

void MapAudioEvents::registerFor(const std::vector<end_map::MapFileRow>& mapFileRows) const {
    const end_map::MapAudioFileName mapAudioFileName;
    for (const end_map::MapFileRow& mapFileRow: mapFileRows) {
        const std::optional<end_map::MapAudioKind> mapAudioKind = mapAudioFileName.kind(mapFileRow.name);
        if (!mapAudioKind) {
            continue;
        }
        const std::string_view eventName = mapAudioFileName.eventName(mapFileRow.name);
        if (this->mapAudioServices.hasAudioEvent(eventName)) {
            std::cerr << std::format("[MapAudio] '{}' is an audio event of the game already: the map's {} is not used\n",
                                     eventName,
                                     mapFileRow.name);
            continue;
        }
        std::string path;
        std::string soundName;
        std::string musicFileName;
        if (*mapAudioKind == end_map::MapAudioKind::sound) {
            soundName = std::format("{}\\{}", mapFolder, eventName);
            path = this->mapAudioServices.soundFilePath(soundName);
        } else {
            musicFileName = std::format("{}\\{}{}", mapFolder, eventName, mapAudioFileName.extension(mapFileRow.name));
            path = this->mapAudioServices.musicFilePath(musicFileName);
        }
        if (!this->mapAudioServices.mountFile(path, mapFileRow.bytes)) {
            std::cerr << std::format("[MapAudio] '{}' is a file of the game already: the map's {} is not used\n",
                                     path,
                                     mapFileRow.name);
            continue;
        }
        if (*mapAudioKind == end_map::MapAudioKind::sound) {
            this->mapAudioServices.addSoundEvent(eventName, soundName);
        } else {
            this->mapAudioServices.addMusicEvent(eventName, musicFileName);
        }
        std::cerr << std::format("[MapAudio] registered {} '{}' ({}, {:d} bytes)\n",
                                 *mapAudioKind == end_map::MapAudioKind::sound ? "sound" : "music",
                                 eventName,
                                 path,
                                 mapFileRow.bytes.size());
    }
}
