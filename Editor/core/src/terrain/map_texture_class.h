#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // A texture class of BlendTileData (the engine's TXTextureClass, WorldHeightMap.h): a square TGA of
    // `width` x `width` source tiles from Terrain.ini, numbered firstTile.. in the map's tile list, rows
    // from the image's bottom. An edge texture class (custom blend edges) has the same fields.
    struct MapTextureClass {
        std::int32_t firstTile = 0;
        std::int32_t numTiles = 0;
        std::int32_t width = 0;
        // The int the engine reads after `width` and drops ("legacy GDF data"; WorldBuilder writes 0).
        // Kept so an unchanged terrain is written back byte for byte. Edge classes have none.
        std::int32_t legacy = 0;
        std::string name;  // the Terrain.ini TerrainType ("AsphaltType1")

        bool operator==(const MapTextureClass&) const = default;
    };
}
