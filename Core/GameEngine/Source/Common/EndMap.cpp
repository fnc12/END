/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

// GeneralsX @feature fnc12 01/12/2026 TheEndMap: the map of the game being played (see EndMap.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/EndMap.h"

#include "Common/EndMapSource.h"
#include "Common/GameState.h"

#include "end_map/end_map_writer.h"

#include <cctype>
#include <variant>

namespace {
    EndMap theEndMap;
}

EndMap* TheEndMap = &theEndMap;

bool EndMap::open(std::string_view mapPath) {
    close();

    // A map extracted from a save game: an EA map's side files are where the map was saved from.
    std::string sourceMapPath(mapPath);
    if (TheGameState != nullptr && TheGameState->isInSaveDirectory(AsciiString(sourceMapPath.c_str()))) {
        sourceMapPath = TheGameState->getSaveGameInfo()->pristineMapName.str();
    }

    const EndMapSource endMapSource;
    std::optional<std::string> bytes = endMapSource.readFile(mapPath);
    if (!bytes) {
        fprintf(stderr, "[EndMap] cannot open the map file '%.*s'\n", int(mapPath.size()), mapPath.data());
        return false;
    }
    std::optional<std::string> ownBytes;
    if (endMapSource.isEndMapFile(*bytes)) {
        ownBytes = *bytes;
    }
    std::variant<end_map::MapContent, std::string> result = endMapSource.readBytes(std::move(*bytes), sourceMapPath);
    if (const std::string* error = std::get_if<std::string>(&result)) {
        fprintf(stderr,
                "[EndMap] the map '%.*s' is refused: %s\n",
                int(mapPath.size()),
                mapPath.data(),
                error->c_str());
        return false;
    }

    this->openMapPath = mapPath;
    this->mapContent = std::move(std::get<end_map::MapContent>(result));
    this->fromEndMapFile = ownBytes.has_value();
    this->endMapFileBytes = std::move(ownBytes);
    DEBUG_LOG(("EndMap::open - '%s': %s, %d map.ini rows, %d strings",
               this->openMapPath.c_str(),
               this->fromEndMapFile ? "END map file" : "EA map converted",
               int(this->mapContent->mapIni.size()),
               int(this->mapContent->mapStrings.size())));
    return true;
}

void EndMap::close() {
    this->openMapPath.clear();
    this->mapContent.reset();
    this->endMapFileBytes.reset();
    this->fromEndMapFile = false;
}

bool EndMap::isOpen() const {
    return this->mapContent.has_value();
}

bool EndMap::isFromEndMapFile() const {
    return this->fromEndMapFile;
}

const std::string& EndMap::mapPath() const {
    return this->openMapPath;
}

const end_map::MapContent& EndMap::content() const {
    return this->mapContent.value();
}

bool EndMap::samePath(std::string_view leftPath, std::string_view rightPath) const {
    if (leftPath.size() != rightPath.size()) {
        return false;
    }
    for (std::size_t index = 0; index < leftPath.size(); ++index) {
        const char left = leftPath.at(index);
        const char right = rightPath.at(index);
        if (isPathSeparator(left) && isPathSeparator(right)) {
            continue;
        }
        if (tolower(static_cast<unsigned char>(left)) != tolower(static_cast<unsigned char>(right))) {
            return false;
        }
    }
    return true;
}

const std::vector<char>* EndMap::chunksFor(std::string_view path) const {
    if (!isOpen() || !samePath(path, this->openMapPath)) {
        return nullptr;
    }
    return &this->mapContent->mapChunks.bytes;
}

const end_map::MapFileRow* EndMap::fileRow(std::string_view name) const {
    if (!isOpen()) {
        return nullptr;
    }
    for (const end_map::MapFileRow& mapFileRow: this->mapContent->mapFiles) {
        if (mapFileRow.name == name) {
            return &mapFileRow;
        }
    }
    return nullptr;
}

std::optional<std::string> EndMap::fileBytes() const {
    if (!isOpen()) {
        return std::nullopt;
    }
    if (!this->endMapFileBytes) {
        const end_map::EndMapWriter endMapWriter;
        std::variant<std::string, end_map::WriteError> result = endMapWriter.write(*this->mapContent);
        if (std::holds_alternative<end_map::WriteError>(result)) {
            DEBUG_CRASH(("EndMap::fileBytes - cannot write '%s': %s",
                         this->openMapPath.c_str(),
                         std::get<end_map::WriteError>(result).message.c_str()));
            return std::nullopt;
        }
        this->endMapFileBytes = std::move(std::get<std::string>(result));
    }
    return this->endMapFileBytes;
}
