#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>

namespace end_editor {

    // A chunk file of one top-level chunk, made from that chunk's data and the name table of the file it
    // comes from: what DataChunkReader reads when a chunk of a map is read again on its own (the SidesList
    // after an edit). The table is written whole, so every name id inside the data still resolves.
    class SingleChunkFile {
      public:
        // Throws ChunkError when the table has no id for the chunk's name.
        std::string make(const std::map<std::uint32_t, std::string>& names,
                         std::string_view chunkName,
                         std::uint16_t version,
                         std::string_view data) const;
    };
}
