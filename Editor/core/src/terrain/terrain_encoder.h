#pragma once

#include "terrain/map_terrain.h"

#include <cstdint>
#include <string>

namespace end_editor {

    // Writes a MapTerrain as WorldBuilder does (WorldHeightMapEdit::saveToFile, WHeightMapEdit.cpp):
    // HeightMapData version 4 and BlendTileData version 8, the chunks' data without their headers.
    // What the decoder kept of the file (the legacy int of a texture class, out-of-range indices) is
    // written back, so encoding a terrain read from a version 4 / version 8 map gives its bytes.
    class TerrainEncoder {
      public:
        static constexpr std::uint16_t heightMapVersion = 4;  // K_HEIGHT_MAP_VERSION_4

        static constexpr std::uint16_t blendTileVersion = 8;  // K_BLEND_TILE_VERSION_8, Zero Hour's

        std::string encodeHeightMapData(const MapTerrain& terrain) const;

        std::string encodeBlendTileData(const MapTerrain& terrain) const;
    };
}
