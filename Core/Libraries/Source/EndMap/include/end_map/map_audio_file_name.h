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

// The names of a map's own audio files in map_files: a sound "audio/sounds/<event>.wav" or a music track
// "audio/music/<event>.mp3" (or .wav). The file name says the audio event the game makes of it while the map is
// loaded (MapAudioEvents in the engine): the event <event>, played by that name like the game's own events. The
// event name keeps its case (the game's event names are case sensitive, "ShipVoiceSelect"); two audio files of one
// map may not differ only in case or kind (ContentChecker), so one name is one event.

#include "map_audio_kind.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace end_map {

    class MapAudioFileName {
      public:
        static constexpr std::string_view soundFolder = "audio/sounds/";

        static constexpr std::string_view musicFolder = "audio/music/";

        static constexpr std::string_view waveExtension = ".wav";

        static constexpr std::string_view mp3Extension = ".mp3";

        static constexpr std::size_t maximumEventNameLength = 64;

        // A sound or a music file name of a map, as the class comment says.
        bool isAudioFileName(std::string_view name) const;

        // The kind of an audio file name, nothing for any other name.
        std::optional<MapAudioKind> kind(std::string_view name) const;

        // The event of an audio file name ("audio/sounds/BurtonRespawn.wav" -> "BurtonRespawn"); "" for any other
        // name.
        std::string_view eventName(std::string_view name) const;

        // The extension of an audio file name (".wav", ".mp3"); "" for any other name.
        std::string_view extension(std::string_view name) const;

        // 1 to maximumEventNameLength characters A-Z, a-z, 0-9 and '_'.
        bool isEventName(std::string_view eventName) const;

        // Whether a file of this kind may have this extension: a sound only .wav (the game's sound players read
        // sounds as WAVE files), music .mp3 or .wav.
        bool takesExtension(MapAudioKind mapAudioKind, std::string_view extension) const;

        // The file name of an event of a kind with an extension; "" when they do not make an audio file name.
        std::string fileName(MapAudioKind mapAudioKind, std::string_view eventName, std::string_view extension) const;

      private:
        // The folder of a kind.
        std::string_view folder(MapAudioKind mapAudioKind) const;
    };
}
