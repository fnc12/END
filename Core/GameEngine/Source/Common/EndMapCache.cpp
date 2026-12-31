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

// The converter cache (see EndMapCache.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/EndMapCache.h"

#include "PlatformCacheDirectory.h"

#include "end_map/content_digester.h"
#include "end_map/ea_map_cache_key.h"
#include "end_map/ea_map_converter.h"
#include "end_map/end_map_reader.h"
#include "end_map/end_map_writer.h"

#include <cstdio>
#include <fstream>
#include <system_error>
#include <variant>

end_map::MapContent EndMapCache::convert(const end_map::EaMapSources& eaMapSources) const {
    const end_map::EaMapConverter eaMapConverter;
    const std::optional<std::filesystem::path> mapPath = entryPath(eaMapSources);
    if (!mapPath) {
        return eaMapConverter.convert(eaMapSources);
    }
    std::filesystem::path digestPath = *mapPath;
    digestPath.replace_extension(".digest");
    if (std::optional<end_map::MapContent> cached = readEntry(*mapPath, digestPath, eaMapSources)) {
        return std::move(*cached);
    }
    end_map::MapContent mapContent = eaMapConverter.convert(eaMapSources);
    writeEntry(*mapPath, digestPath, mapContent);
    return mapContent;
}

std::optional<std::filesystem::path> EndMapCache::entryPath(const end_map::EaMapSources& eaMapSources) const {
    const std::optional<std::filesystem::path> cacheDirectory = directory();
    if (!cacheDirectory) {
        return std::nullopt;
    }
    const end_map::EaMapCacheKey eaMapCacheKey;
    return *cacheDirectory / (eaMapCacheKey.compute(eaMapSources) + ".endmap");
}

std::optional<std::filesystem::path> EndMapCache::directory() const {
    const std::optional<std::filesystem::path> userCacheDirectory = Platform::GetUserCacheDirectory();
    if (!userCacheDirectory) {
        return std::nullopt;
    }
    return *userCacheDirectory / "endmap";
}

std::optional<std::string> EndMapCache::readFile(const std::filesystem::path& path) const {
    std::ifstream stream(path, std::ios::binary | std::ios::ate);
    if (!stream) {
        return std::nullopt;
    }
    // The file in one read of its size: byte by byte (istreambuf_iterator) it took a third of the time of an EA
    // map's identity, and the replay list asks for the identity of every map.
    const std::streamoff size = stream.tellg();
    if (size < 0) {
        return std::nullopt;
    }
    std::string bytes(static_cast<std::size_t>(size), '\0');
    stream.seekg(0, std::ios::beg);
    if (!stream.read(bytes.data(), static_cast<std::streamsize>(bytes.size()))) {
        return std::nullopt;
    }
    return bytes;
}

bool EndMapCache::writeFile(const std::filesystem::path& path, std::string_view bytes) const {
    // Next to the target, then renamed over it: a reader never sees half a file.
    std::filesystem::path temporaryPath = path;
    temporaryPath += ".tmp";
    {
        std::ofstream stream(temporaryPath, std::ios::binary | std::ios::trunc);
        if (!stream) {
            return false;
        }
        stream.write(bytes.data(), std::streamsize(bytes.size()));
        if (!stream) {
            return false;
        }
    }
    std::error_code errorCode;
    std::filesystem::rename(temporaryPath, path, errorCode);
    if (errorCode) {
        std::filesystem::remove(temporaryPath, errorCode);
        return false;
    }
    return true;
}

std::string EndMapCache::digestText(const end_map::ContentDigest& contentDigest) const {
    char numbers[64];
    snprintf(numbers,
             sizeof(numbers),
             "%08X %llu ",
             unsigned(contentDigest.crc),
             static_cast<unsigned long long>(contentDigest.size));
    return std::string(numbers) + contentDigest.sha256Hex() + "\n";
}

std::optional<end_map::MapContent> EndMapCache::readEntry(const std::filesystem::path& mapPath,
                                                          const std::filesystem::path& digestPath,
                                                          const end_map::EaMapSources& eaMapSources) const {
    std::optional<std::string> bytes = readFile(mapPath);
    if (!bytes) {
        return std::nullopt;
    }
    const std::string entryName = mapPath.filename().string();
    const end_map::EndMapReader endMapReader;
    std::variant<end_map::MapContent, end_map::ReadError> result = endMapReader.read(std::move(*bytes));
    if (const end_map::ReadError* readError = std::get_if<end_map::ReadError>(&result)) {
        fprintf(stderr,
                "[EndMapCache] the entry %s is refused (%s); converting again\n",
                entryName.c_str(),
                readError->message.c_str());
        return std::nullopt;
    }
    end_map::MapContent& mapContent = std::get<end_map::MapContent>(result);
    if (mapContent.mapInfo.converterVersion != end_map::EaMapConverter::version ||
        mapContent.mapInfo.game != std::int64_t(eaMapSources.game)) {
        fprintf(stderr, "[EndMapCache] the entry %s is not this converter's; converting again\n", entryName.c_str());
        return std::nullopt;
    }
    const end_map::ContentDigester contentDigester;
    const std::optional<std::string> storedDigest = readFile(digestPath);
    if (!storedDigest || *storedDigest != digestText(contentDigester.digest(mapContent))) {
        fprintf(stderr, "[EndMapCache] the entry %s does not match its digest; converting again\n", entryName.c_str());
        return std::nullopt;
    }
    return std::move(mapContent);
}

void EndMapCache::writeEntry(const std::filesystem::path& mapPath,
                             const std::filesystem::path& digestPath,
                             const end_map::MapContent& mapContent) const {
    const end_map::EndMapWriter endMapWriter;
    std::variant<std::string, end_map::WriteError> written = endMapWriter.write(mapContent);
    if (const end_map::WriteError* writeError = std::get_if<end_map::WriteError>(&written)) {
        fprintf(stderr,
                "[EndMapCache] cannot write the entry %s: %s\n",
                mapPath.filename().string().c_str(),
                writeError->message.c_str());
        return;
    }
    std::error_code errorCode;
    std::filesystem::create_directories(mapPath.parent_path(), errorCode);
    const end_map::ContentDigester contentDigester;
    // The map first, its digest last: an entry cut off in between does not match and is made again.
    if (!writeFile(mapPath, std::get<std::string>(written)) ||
        !writeFile(digestPath, digestText(contentDigester.digest(mapContent)))) {
        fprintf(stderr,
                "[EndMapCache] cannot write the entry %s in %s\n",
                mapPath.filename().string().c_str(),
                mapPath.parent_path().string().c_str());
    }
}
