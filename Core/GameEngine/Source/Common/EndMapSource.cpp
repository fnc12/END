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

// A map as END map content (see EndMapSource.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/EndMapSource.h"

#include "Common/EndMapCache.h"

#include "Common/file.h"
#include "Common/FileSystem.h"

#include "end_map/ea_map_sources.h"
#include "end_map/end_map_reader.h"
#include "end_map/format.h"

std::optional<std::string> EndMapSource::readFile(std::string_view path) const {
    const std::string pathText(path);
    File* file = TheFileSystem->openFile(pathText.c_str(), File::READ | File::BINARY);
    if (file == nullptr) {
        return std::nullopt;
    }
    std::string bytes(file->size(), '\0');
    const Int bytesRead = bytes.empty() ? 0 : file->read(bytes.data(), Int(bytes.size()));
    file->close();
    if (bytesRead != Int(bytes.size())) {
        return std::nullopt;
    }
    return bytes;
}

bool EndMapSource::isEndMapFile(std::string_view bytes) const {
    return bytes.starts_with(end_map::Format::sqliteHeaderMagic);
}

std::optional<std::string> EndMapSource::sideFileFolder(std::string_view sourceMapPath) const {
    if (sourceMapPath.size() < 4) {
        return std::nullopt;
    }
    const std::string path(sourceMapPath);
    const char* separator = getLastPathSeparator(path.c_str());
    if (separator == nullptr) {
        return std::string();
    }
    return std::string(path.c_str(), separator);
}

std::optional<EaMapSideFilePaths> EndMapSource::sideFilePaths(std::string_view sourceMapPath) const {
    const std::optional<std::string> folder = sideFileFolder(sourceMapPath);
    if (!folder) {
        return std::nullopt;
    }
    const std::string sourcePath(sourceMapPath);
    const char* fileName = getFileName(sourcePath.c_str());
    const char* extension = getExtension(fileName);
    const std::string baseName = extension != nullptr ? std::string(fileName, extension) : std::string();
    EaMapSideFilePaths eaMapSideFilePaths;
    eaMapSideFilePaths.mapIni = *folder + "/map.ini";
    eaMapSideFilePaths.soloIni = *folder + "/solo.ini";
    eaMapSideFilePaths.mapStringFile = *folder + "\\map.str";
    eaMapSideFilePaths.assetUsage = *folder + "\\AssetUsage.txt";
    eaMapSideFilePaths.readme = *folder + "\\readme.txt";
    eaMapSideFilePaths.preview = *folder + "\\" + baseName + ".tga";
    return eaMapSideFilePaths;
}

std::variant<end_map::MapContent, std::string> EndMapSource::read(std::string_view mapPath,
                                                                  std::string_view sourceMapPath) const {
    std::optional<std::string> bytes = readFile(mapPath);
    if (!bytes) {
        return std::string("cannot open the map file '") + std::string(mapPath) + "'";
    }
    return readBytes(std::move(*bytes), sourceMapPath);
}

std::variant<end_map::MapContent, std::string> EndMapSource::readBytes(std::string bytes,
                                                                       std::string_view sourceMapPath) const {
    if (isEndMapFile(bytes)) {
        const end_map::EndMapReader endMapReader;
        std::variant<end_map::MapContent, end_map::ReadError> result = endMapReader.read(std::move(bytes));
        if (const end_map::ReadError* readError = std::get_if<end_map::ReadError>(&result)) {
            return readError->message;
        }
        return std::move(std::get<end_map::MapContent>(result));
    }

    // An EA map: its side files (EaMapSideFilePaths).
    std::optional<std::string> mapIni;
    std::optional<std::string> soloIni;
    std::optional<std::string> mapStringFile;
    std::optional<std::string> assetUsage;
    std::optional<std::string> readme;
    std::optional<std::string> preview;
    if (const std::optional<EaMapSideFilePaths> eaMapSideFilePaths = sideFilePaths(sourceMapPath)) {
        mapIni = readFile(eaMapSideFilePaths->mapIni);
        soloIni = readFile(eaMapSideFilePaths->soloIni);
        mapStringFile = readFile(eaMapSideFilePaths->mapStringFile);
        assetUsage = readFile(eaMapSideFilePaths->assetUsage);
        readme = readFile(eaMapSideFilePaths->readme);
        preview = readFile(eaMapSideFilePaths->preview);
    }

    end_map::EaMapSources eaMapSources;
#if RTS_GENERALS
    eaMapSources.game = end_map::Game::generals;
#else
    eaMapSources.game = end_map::Game::zeroHour;
#endif
    eaMapSources.map = bytes;
    const auto view = [](const std::optional<std::string>& text) -> std::optional<std::string_view> {
        if (!text) {
            return std::nullopt;
        }
        return std::string_view(*text);
    };
    eaMapSources.mapIni = view(mapIni);
    eaMapSources.soloIni = view(soloIni);
    eaMapSources.mapStringFile = view(mapStringFile);
    eaMapSources.preview = view(preview);
    eaMapSources.readme = view(readme);
    eaMapSources.assetUsage = view(assetUsage);

    // Through the converter cache (7.6): the same content, and the
    // converted map is kept as an .endmap file.
    const EndMapCache endMapCache;
    return endMapCache.convert(eaMapSources);
}
