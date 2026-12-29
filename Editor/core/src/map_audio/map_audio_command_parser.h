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

#include "command_arguments.h"
#include "commands.h"
#include "map_audio/commands/map_audio_edit.h"

#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace end_editor {

    // Reads a command of the map's own audio ("map.audio.*") once, at the C ABI boundary (commands::parse hands it
    // over): the event name (end_map::MapAudioFileName::isEventName) and the kind are checked, so a malformed one is
    // refused with its error before anything runs. The file itself is read and checked when the command runs
    // (MapAudioEditor).
    class MapAudioCommandParser {
      public:
        // Whether `name` is one of its commands.
        bool handles(std::string_view name) const;

        // `name` is the whole command name ("map.audio.add"), `arguments` what follows it (decoded).
        std::variant<MapAudioEdit, commands::Error> parse(std::string_view name,
                                                          const commands::CommandArguments& arguments) const;

      private:
        std::variant<MapAudioEdit, commands::Error> parseAdd(std::string_view name,
                                                             const commands::CommandArguments& arguments) const;

        std::variant<MapAudioEdit, commands::Error> parseDelete(std::string_view name,
                                                                const commands::CommandArguments& arguments) const;

        // "sound" or "music"; nothing for another word.
        std::optional<end_map::MapAudioKind> parseKind(std::string_view text) const;

        commands::Error error(std::string_view code, std::string note) const;

        commands::Error missing(std::string_view name, std::string_view what) const;

        commands::Error bad(std::string_view name, std::string_view what) const;
    };
}
