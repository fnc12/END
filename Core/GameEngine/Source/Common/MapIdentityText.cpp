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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/MapIdentityText.h"

#include <charconv>
#include <cstddef>
#include <format>

std::string MapIdentityText::write(std::string_view build, const Records& records) const {
    std::string text = this->headerLine(build) + "\n";
    for (const auto& [mapPath, record]: records) {
        bool writable = this->isWritable(mapPath);
        for (const MapFileStamp& mapFileStamp: record.sources) {
            writable = writable && this->isWritable(mapFileStamp.path);
        }
        if (!writable) {
            continue;
        }
        text += std::format("map\t{}\t{}\t{}\t{}\n", mapPath, record.crc, record.size, record.sources.size());
        for (const MapFileStamp& mapFileStamp: record.sources) {
            text += std::format("file\t{}\t{}\t{}\t{}\n",
                                mapFileStamp.path,
                                mapFileStamp.exists ? 1 : 0,
                                mapFileStamp.size,
                                mapFileStamp.timestamp);
        }
    }
    return text;
}

MapIdentityText::Records MapIdentityText::read(std::string_view build, std::string_view text) const {
    const std::vector<std::string_view> lines = this->linesOf(text);
    if (lines.empty() || lines.at(0) != this->headerLine(build)) {
        return {};
    }
    Records records;
    std::size_t lineIndex = 1;
    while (lineIndex < lines.size()) {
        const std::vector<std::string_view> mapFields = this->fieldsOf(lines.at(lineIndex));
        ++lineIndex;
        if (mapFields.size() != 5 || mapFields.at(0) != "map") {
            return {};
        }
        const std::optional<std::uint32_t> crc = this->numberOf<std::uint32_t>(mapFields.at(2));
        const std::optional<std::uint32_t> size = this->numberOf<std::uint32_t>(mapFields.at(3));
        const std::optional<std::size_t> fileCount = this->numberOf<std::size_t>(mapFields.at(4));
        if (!crc || !size || !fileCount || *fileCount > lines.size() - lineIndex) {
            return {};
        }
        MapIdentityRecord record;
        record.mapPath = std::string(mapFields.at(1));
        record.crc = *crc;
        record.size = *size;
        for (std::size_t fileNumber = 0; fileNumber < *fileCount; ++fileNumber) {
            const std::vector<std::string_view> fileFields = this->fieldsOf(lines.at(lineIndex));
            ++lineIndex;
            if (fileFields.size() != 5 || fileFields.at(0) != "file") {
                return {};
            }
            const std::optional<int> exists = this->numberOf<int>(fileFields.at(2));
            const std::optional<std::int64_t> fileSize = this->numberOf<std::int64_t>(fileFields.at(3));
            const std::optional<std::int64_t> timestamp = this->numberOf<std::int64_t>(fileFields.at(4));
            if (!exists || !fileSize || !timestamp || (*exists != 0 && *exists != 1)) {
                return {};
            }
            MapFileStamp mapFileStamp;
            mapFileStamp.path = std::string(fileFields.at(1));
            mapFileStamp.exists = *exists == 1;
            mapFileStamp.size = *fileSize;
            mapFileStamp.timestamp = *timestamp;
            record.sources.push_back(std::move(mapFileStamp));
        }
        std::string mapPath = record.mapPath;
        records[std::move(mapPath)] = std::move(record);
    }
    return records;
}

std::string MapIdentityText::headerLine(std::string_view build) const {
    return std::format("END map identities 1\t{}", build);
}

bool MapIdentityText::isWritable(std::string_view path) const {
    return path.find_first_of("\t\n") == std::string_view::npos;
}

std::vector<std::string_view> MapIdentityText::linesOf(std::string_view text) const {
    std::vector<std::string_view> lines;
    std::size_t start = 0;
    while (start < text.size()) {
        const std::size_t lineBreak = text.find('\n', start);
        if (lineBreak == std::string_view::npos) {
            lines.push_back(text.substr(start));
            return lines;
        }
        lines.push_back(text.substr(start, lineBreak - start));
        start = lineBreak + 1;
    }
    return lines;
}

std::vector<std::string_view> MapIdentityText::fieldsOf(std::string_view line) const {
    std::vector<std::string_view> fields;
    std::size_t start = 0;
    while (true) {
        const std::size_t tab = line.find('\t', start);
        if (tab == std::string_view::npos) {
            fields.push_back(line.substr(start));
            return fields;
        }
        fields.push_back(line.substr(start, tab - start));
        start = tab + 1;
    }
}

template<typename Number>
std::optional<Number> MapIdentityText::numberOf(std::string_view text) const {
    Number number = 0;
    const std::from_chars_result result = std::from_chars(text.data(), text.data() + text.size(), number);
    if (result.ec != std::errc() || result.ptr != text.data() + text.size()) {
        return std::nullopt;
    }
    return number;
}
