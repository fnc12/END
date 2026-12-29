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

#include "map_audio/commands/map_audio_edit.h"
#include "map_audio/map_audio_edit_result.h"

#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace end_editor {

    // Runs one edit of a map's own audio (map.audio.*) on its audio files: end_map::MapAudioFileName -> the file's
    // bytes, as the END map saved from it carries them in map_files. map.audio.add reads the file and refuses one the
    // END map would refuse (end_map::MapAudioFileChecker, a value larger than the map file takes), so a save never
    // fails on it.
    class MapAudioEditor {
      public:
        // Done: `audioFiles` changed.
        MapAudioEditResult run(const MapAudioEdit& mapAudioEdit, std::map<std::string, std::string>& audioFiles) const;

      private:
        MapAudioEditResult add(const AddMapAudio& addMapAudio, std::map<std::string, std::string>& audioFiles) const;

        MapAudioEditResult remove(const DeleteMapAudio& deleteMapAudio,
                                  std::map<std::string, std::string>& audioFiles) const;

        // The audio file of an event, its name in any case: its entry, or end.
        std::map<std::string, std::string>::iterator findEvent(std::map<std::string, std::string>& audioFiles,
                                                               std::string_view eventName) const;

        // The file's bytes, nothing when it cannot be read.
        std::optional<std::string> readFile(const std::string& filePath) const;

        std::string lowercase(std::string_view text) const;

        MapAudioEditResult refused(std::string error) const;

        MapAudioEditResult done(std::string done) const;
    };
}
