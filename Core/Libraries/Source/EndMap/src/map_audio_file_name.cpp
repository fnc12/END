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

#include "end_map/map_audio_file_name.h"

namespace end_map {

    bool MapAudioFileName::isAudioFileName(std::string_view name) const {
        return this->kind(name).has_value();
    }

    std::optional<MapAudioKind> MapAudioFileName::kind(std::string_view name) const {
        for (const MapAudioKind mapAudioKind: {MapAudioKind::sound, MapAudioKind::music}) {
            const std::string_view kindFolder = this->folder(mapAudioKind);
            if (!name.starts_with(kindFolder)) {
                continue;
            }
            const std::string_view rest = name.substr(kindFolder.size());
            const std::size_t dot = rest.rfind('.');
            if (dot == std::string_view::npos) {
                return std::nullopt;
            }
            if (!this->isEventName(rest.substr(0, dot)) || !this->takesExtension(mapAudioKind, rest.substr(dot))) {
                return std::nullopt;
            }
            return mapAudioKind;
        }
        return std::nullopt;
    }

    std::string_view MapAudioFileName::eventName(std::string_view name) const {
        const std::optional<MapAudioKind> mapAudioKind = this->kind(name);
        if (!mapAudioKind) {
            return {};
        }
        const std::string_view rest = name.substr(this->folder(*mapAudioKind).size());
        return rest.substr(0, rest.rfind('.'));
    }

    std::string_view MapAudioFileName::extension(std::string_view name) const {
        if (!this->isAudioFileName(name)) {
            return {};
        }
        return name.substr(name.rfind('.'));
    }

    bool MapAudioFileName::isEventName(std::string_view eventName) const {
        if (eventName.empty() || eventName.size() > maximumEventNameLength) {
            return false;
        }
        for (const char character: eventName) {
            const bool isLetter = (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z');
            const bool isDigit = character >= '0' && character <= '9';
            if (!isLetter && !isDigit && character != '_') {
                return false;
            }
        }
        return true;
    }

    bool MapAudioFileName::takesExtension(MapAudioKind mapAudioKind, std::string_view extension) const {
        if (extension == waveExtension) {
            return true;
        }
        return mapAudioKind == MapAudioKind::music && extension == mp3Extension;
    }

    std::string MapAudioFileName::fileName(MapAudioKind mapAudioKind,
                                           std::string_view eventName,
                                           std::string_view extension) const {
        if (!this->isEventName(eventName) || !this->takesExtension(mapAudioKind, extension)) {
            return {};
        }
        std::string name(this->folder(mapAudioKind));
        name += eventName;
        name += extension;
        return name;
    }

    std::string_view MapAudioFileName::folder(MapAudioKind mapAudioKind) const {
        switch (mapAudioKind) {
            case MapAudioKind::sound:
                return soundFolder;
            case MapAudioKind::music:
                return musicFolder;
        }
        return soundFolder;
    }
}
