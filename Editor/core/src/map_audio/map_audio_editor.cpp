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

#include "map_audio/map_audio_editor.h"

#include "overloaded.h"

#include "end_map/map_audio_file_checker.h"
#include "end_map/map_audio_file_name.h"
#include "end_map/read_limits.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

namespace end_editor {

    MapAudioEditResult MapAudioEditor::run(const MapAudioEdit& mapAudioEdit,
                                           std::map<std::string, std::string>& audioFiles) const {
        return std::visit(Overloaded{[&](const AddMapAudio& addMapAudio) {
                                         return this->add(addMapAudio, audioFiles);
                                     },
                                     [&](const DeleteMapAudio& deleteMapAudio) {
                                         return this->remove(deleteMapAudio, audioFiles);
                                     }},
                          mapAudioEdit);
    }

    MapAudioEditResult MapAudioEditor::add(const AddMapAudio& addMapAudio,
                                           std::map<std::string, std::string>& audioFiles) const {
        const end_map::MapAudioFileName mapAudioFileName;
        const std::string extension = this->lowercase(std::filesystem::path(addMapAudio.filePath).extension().string());
        if (!mapAudioFileName.takesExtension(addMapAudio.mapAudioKind, extension)) {
            if (addMapAudio.mapAudioKind == end_map::MapAudioKind::sound) {
                return this->refused("a sound is a .wav file (mono, PCM or IMA ADPCM): " + addMapAudio.filePath);
            }
            return this->refused("music is a .mp3 or .wav file: " + addMapAudio.filePath);
        }
        const std::optional<std::string> bytes = this->readFile(addMapAudio.filePath);
        if (!bytes) {
            return this->refused("cannot read " + addMapAudio.filePath);
        }
        if (bytes->size() > std::size_t(end_map::ReadLimits().maximumValueSize)) {
            return this->refused(addMapAudio.filePath + " is larger than a map file takes (32 MB)");
        }
        const end_map::MapAudioFileChecker mapAudioFileChecker;
        if (const auto problem = mapAudioFileChecker.check(addMapAudio.mapAudioKind,
                                                           extension,
                                                           std::vector<char>(bytes->begin(), bytes->end()))) {
            return this->refused(addMapAudio.filePath + ": " + *problem);
        }
        std::string what = "Added";
        if (const auto existing = this->findEvent(audioFiles, addMapAudio.eventName); existing != audioFiles.end()) {
            audioFiles.erase(existing);
            what = "Replaced";
        }
        const std::string fileName =
            mapAudioFileName.fileName(addMapAudio.mapAudioKind, addMapAudio.eventName, extension);
        audioFiles.insert_or_assign(fileName, *bytes);
        std::string kind = "sound";
        if (addMapAudio.mapAudioKind == end_map::MapAudioKind::music) {
            kind = "music";
        }
        return this->done(what + " the map's " + kind + " " + addMapAudio.eventName + " (" + fileName + ", " +
                          std::to_string(bytes->size()) + " bytes)");
    }

    MapAudioEditResult MapAudioEditor::remove(const DeleteMapAudio& deleteMapAudio,
                                              std::map<std::string, std::string>& audioFiles) const {
        const auto existing = this->findEvent(audioFiles, deleteMapAudio.eventName);
        if (existing == audioFiles.end()) {
            return this->refused("the map has no audio named " + deleteMapAudio.eventName);
        }
        const std::string fileName = existing->first;
        audioFiles.erase(existing);
        return this->done("Deleted the map's audio " + deleteMapAudio.eventName + " (" + fileName + ")");
    }

    std::map<std::string, std::string>::iterator
    MapAudioEditor::findEvent(std::map<std::string, std::string>& audioFiles, std::string_view eventName) const {
        const end_map::MapAudioFileName mapAudioFileName;
        const std::string wanted = this->lowercase(eventName);
        return std::find_if(audioFiles.begin(), audioFiles.end(), [&](const auto& entry) {
            return this->lowercase(mapAudioFileName.eventName(entry.first)) == wanted;
        });
    }

    std::optional<std::string> MapAudioEditor::readFile(const std::string& filePath) const {
        std::ifstream stream(std::filesystem::path(filePath), std::ios::binary);
        if (!stream) {
            return std::nullopt;
        }
        std::string bytes((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
        if (stream.bad()) {
            return std::nullopt;
        }
        return bytes;
    }

    std::string MapAudioEditor::lowercase(std::string_view text) const {
        std::string result(text);
        std::transform(result.begin(), result.end(), result.begin(), [](char character) {
            if (character >= 'A' && character <= 'Z') {
                return char(character - 'A' + 'a');
            }
            return character;
        });
        return result;
    }

    MapAudioEditResult MapAudioEditor::refused(std::string error) const {
        return MapAudioEditResult{std::move(error), {}};
    }

    MapAudioEditResult MapAudioEditor::done(std::string done) const {
        return MapAudioEditResult{{}, std::move(done)};
    }
}
