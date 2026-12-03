#pragma once

#include "data_chunk.h"
#include "terrain/map_terrain.h"

#include <cstdint>
#include <string>
#include <vector>

namespace end_editor {

    // Reads the terrain chunks into a MapTerrain like the engine's readers (WorldHeightMap.cpp,
    // ParseHeightMapData and ParseBlendTileData, every version of MapReaderWriterInfo.h). Throws
    // ChunkError when a chunk is damaged.
    class TerrainDecoder {
      public:
        // HeightMapData's data (the reader inside the chunk).
        void decodeHeightMapData(DataChunkReader& file, std::uint16_t version, MapTerrain& terrain) const;

        // BlendTileData's data, after HeightMapData. Out-of-range indices become 0 like the engine's
        // (MapTerrain::repairedIndexes keeps what the file held) and are counted in `warnings`.
        void decodeBlendTileData(DataChunkReader& file,
                                 std::uint16_t version,
                                 MapTerrain& terrain,
                                 std::vector<std::string>& warnings) const;
    };
}
