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

#pragma once

#include "Common/AsciiString.h"
#include "Common/MapReaderWriterInfo.h"

#include <vector>

// GeneralsX @refactor fnc12 01/12/2026 Moved here from Common/MapReaderWriterInfo.h and the two
// identical copies of DataChunk.cpp (Generals, GeneralsMD); the buffer is a std::vector.
// GeneralsX @feature fnc12 01/12/2026 Every map is read through END map content
// (docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md 7.4): for the map TheEndMap has open it serves that
// map's map_chunks blob, and any other file that is an END map file (an .endmap, a save game's
// embedded map) gives its map_chunks blob too. The DataChunk readers see the bytes a .map holds.
// GeneralsX @refactor fnc12 01/12/2026 Overrides written without virtual (AGENTS.md).

/** An instance of InputStream that reads a whole file into memory (unpacking a compressed one). */
class CachedFileInputStream : public ChunkInputStream {
  public:
    Bool open(AsciiString path);  ///< Returns true if open succeeded.
    void close();  ///< Explict close.  Destructor closes if file is left open.
    Int read(void* pData, Int numBytes) override;
    UnsignedInt tell() override;
    Bool absoluteSeek(UnsignedInt pos) override;
    Bool eof() override;
    void rewind();

  private:
    void decompressIfCompressed();

    std::vector<char> buffer;

    Int position = 0;
};
