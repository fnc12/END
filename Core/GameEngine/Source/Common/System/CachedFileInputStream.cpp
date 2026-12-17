/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

// GeneralsX @refactor fnc12 01/12/2026 Moved here from DataChunk.cpp (see CachedFileInputStream.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/CachedFileInputStream.h"

#include "Compression.h"
#include "Common/EndMap.h"
#include "Common/EndMapSource.h"

#include <variant>

Bool CachedFileInputStream::open(AsciiString path) {
    this->buffer.clear();
    this->position = 0;

    // GeneralsX @feature fnc12 01/12/2026 The map being loaded: its chunks from TheEndMap.
    if (const std::vector<char>* chunks = TheEndMap->chunksFor(path.str())) {
        this->buffer = *chunks;
    } else {
        const EndMapSource endMapSource;
        std::optional<std::string> bytes = endMapSource.readFile(path.str());
        if (bytes) {
            // GeneralsX @feature fnc12 01/12/2026 Any other END map file: its chunks.
            if (endMapSource.isEndMapFile(*bytes)) {
                std::variant<end_map::MapContent, std::string> result =
                    endMapSource.readBytes(std::move(*bytes), path.str());
                if (end_map::MapContent* mapContent = std::get_if<end_map::MapContent>(&result)) {
                    this->buffer = std::move(mapContent->mapChunks.bytes);
                } else {
                    DEBUG_LOG(("CachedFileInputStream::open - '%s' is refused: %s",
                               path.str(),
                               std::get<std::string>(result).c_str()));
                }
            } else {
                this->buffer.assign(bytes->begin(), bytes->end());
            }
        }
    }

    decompressIfCompressed();
    return !this->buffer.empty();
}

void CachedFileInputStream::decompressIfCompressed() {
    const Int size = Int(this->buffer.size());
    if (!CompressionManager::isDataCompressed(this->buffer.data(), size)) {
        return;
    }
    const Int uncompressedSize = CompressionManager::getUncompressedSize(this->buffer.data(), size);
    std::vector<char> uncompressed(uncompressedSize);
    const Int actualSize =
        CompressionManager::decompressData(this->buffer.data(), size, uncompressed.data(), uncompressedSize);
    // When decompression fails, maybe we invalidly thought it was compressed: the data is used as it is.
    if (actualSize == uncompressedSize) {
        this->buffer = std::move(uncompressed);
    }
}

void CachedFileInputStream::close() {
    this->buffer.clear();
    this->buffer.shrink_to_fit();
    this->position = 0;
}

Int CachedFileInputStream::read(void* pData, Int numBytes) {
    if (this->buffer.empty()) {
        return 0;
    }
    const Int size = Int(this->buffer.size());
    if (numBytes + this->position > size) {
        numBytes = size - this->position;
    }
    if (numBytes) {
        memcpy(pData, this->buffer.data() + this->position, numBytes);
        this->position += numBytes;
    }
    return numBytes;
}

UnsignedInt CachedFileInputStream::tell() {
    return this->position;
}

Bool CachedFileInputStream::absoluteSeek(UnsignedInt pos) {
    const UnsignedInt size = UnsignedInt(this->buffer.size());
    if (pos > size) {
        pos = size;
    }
    this->position = Int(pos);
    return true;
}

Bool CachedFileInputStream::eof() {
    return Int(this->buffer.size()) == this->position;
}

void CachedFileInputStream::rewind() {
    this->position = 0;
}
