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

#include <string_view>
#include <vector>

namespace end_map {
    struct MapFileRow;
}

class MapAudioServices;

// A map's own audio files (end_map::MapAudioFileName, "audio/sounds/<event>.wav", "audio/music/<event>.mp3") as audio
// events of the game while the map is loaded: GameLogic makes them when it opens the map, after its other files are
// mounted. Each file is mounted where the audio manager opens its event's file, in a folder of its own
// (soundFolder: "Data\Audio\Sounds\EndMap\<event>.wav", "Data\Audio\Tracks\EndMap\<event>.mp3", so no game file
// has the path), and the event is registered by its name: a sound effect, heard by everyone, in the world when it
// is played at a place, or a music track the map plays by its name. Every audio player of the game (Miles, MiniAudio,
// OpenAL) opens the files through the file system, so all play them. The events are level specific
// (MapAudioEventInfo): the audio manager deletes them when the game ends, and the file system unmounts the files
// (GameLogic::reset). A map only adds names: an event the game has already is the game's, the map's file of that
// name is left out (logged).
class MapAudioEvents {
  public:
    // The folder of the map's audio files under the game's Sounds and Tracks folders.
    static constexpr std::string_view mapFolder = "EndMap";

    explicit MapAudioEvents(MapAudioServices& mapAudioServices);

    void registerFor(const std::vector<end_map::MapFileRow>& mapFileRows) const;

  private:
    MapAudioServices& mapAudioServices;
};
