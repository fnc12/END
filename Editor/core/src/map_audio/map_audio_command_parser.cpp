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

#include "map_audio/map_audio_command_parser.h"

#include "end_map/map_audio_file_name.h"

namespace end_editor {

    bool MapAudioCommandParser::handles(std::string_view name) const {
        return name.starts_with("map.audio.");
    }

    std::variant<MapAudioEdit, commands::Error>
    MapAudioCommandParser::parse(std::string_view name, const commands::CommandArguments& arguments) const {
        if (name == "map.audio.add") {
            return this->parseAdd(name, arguments);
        }
        if (name == "map.audio.delete") {
            return this->parseDelete(name, arguments);
        }
        return this->error("error:unknown_command", std::string(name) + ": no such command");
    }

    std::variant<MapAudioEdit, commands::Error>
    MapAudioCommandParser::parseAdd(std::string_view name, const commands::CommandArguments& arguments) const {
        if (arguments.size() < 3 || arguments[2].empty()) {
            return this->missing(name, "<event name>\t<sound|music>\t<file path>");
        }
        const end_map::MapAudioFileName mapAudioFileName;
        if (!mapAudioFileName.isEventName(arguments[0])) {
            return this->bad(name, "an event name is 1 to 64 letters, digits and '_'");
        }
        const std::optional<end_map::MapAudioKind> mapAudioKind = this->parseKind(arguments[1]);
        if (!mapAudioKind) {
            return this->bad(name, "the kind is sound or music");
        }
        return MapAudioEdit{AddMapAudio{std::string(arguments[0]), *mapAudioKind, std::string(arguments[2])}};
    }

    std::variant<MapAudioEdit, commands::Error>
    MapAudioCommandParser::parseDelete(std::string_view name, const commands::CommandArguments& arguments) const {
        if (arguments[0].empty()) {
            return this->missing(name, "the event name");
        }
        const end_map::MapAudioFileName mapAudioFileName;
        if (!mapAudioFileName.isEventName(arguments[0])) {
            return this->bad(name, "an event name is 1 to 64 letters, digits and '_'");
        }
        return MapAudioEdit{DeleteMapAudio{std::string(arguments[0])}};
    }

    std::optional<end_map::MapAudioKind> MapAudioCommandParser::parseKind(std::string_view text) const {
        if (text == "sound") {
            return end_map::MapAudioKind::sound;
        }
        if (text == "music") {
            return end_map::MapAudioKind::music;
        }
        return std::nullopt;
    }

    commands::Error MapAudioCommandParser::error(std::string_view code, std::string note) const {
        return commands::Error{std::string(code), std::move(note), std::nullopt, {}};
    }

    commands::Error MapAudioCommandParser::missing(std::string_view name, std::string_view what) const {
        return this->error("error:missing_argument", std::string(name) + ": missing " + std::string(what));
    }

    commands::Error MapAudioCommandParser::bad(std::string_view name, std::string_view what) const {
        return this->error("error:bad_argument", std::string(name) + ": " + std::string(what));
    }
}
