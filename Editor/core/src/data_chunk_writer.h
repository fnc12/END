#pragma once

#include "data_chunk.h"

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace end_editor {

    // Writer of the engine's DataChunk files (DataChunkOutput, DataChunk.cpp), the counterpart of
    // DataChunkReader: chunks of {uint32 name id, uint16 version, int32 size, data}, nested, little endian,
    // and at the end the "CkMp" table of contents that maps the name ids (numbered from 1 in the order the
    // names are first used) to their names. Dict keys are names too.
    class DataChunkWriter {
      public:
        // Opens a chunk inside the open one (or at the top level); its size is written when it closes.
        void openChunk(std::string_view name, std::uint16_t version);

        void closeChunk();

        void writeInt(std::int32_t value);

        void writeReal(float value);

        void writeByte(std::uint8_t value);

        void writeBytes(std::string_view bytes);

        void writeAsciiString(std::string_view text);

        // UTF-8 in, UTF-16 in the file (DataChunkOutput::writeUnicodeString).
        void writeUnicodeString(std::string_view text);

        // DataChunkOutput::writeDict: the count, then each key's name id and type code, then the value.
        void writeDict(const Dict& dict);

        // The whole file: the table of contents, then the chunks. Every chunk must be closed.
        std::string file() const;

      private:
        std::uint32_t nameId(std::string_view name);

        std::string body;
        std::vector<std::string> names;  // in id order, from 1
        std::map<std::string, std::uint32_t, std::less<>> ids;
        std::vector<std::size_t> openSizes;  // where each open chunk's size goes
    };
}
