#pragma once

#include "terrain/map_terrain.h"

#include <cstdint>

namespace end_editor {

    // WorldBuilder's WorldHeightMapEdit::setHeight: a sample's height, and the passability bits of the
    // four cells around it from the engine's rule (CliffRule::setCellCliffFlagFromHeights), so a height
    // edit recomputes the cells it touches and overwrites what was painted there (owner's decision 4).
    class TerrainHeightWriter {
      public:
        // Nothing outside the map; the bits even when the height is the same (WorldBuilder's tools set
        // every sample their brush passes over).
        void setHeight(MapTerrain& terrain, std::int32_t x, std::int32_t y, std::uint8_t height) const;

        // The sample's height, 0 outside the map.
        std::uint8_t height(const MapTerrain& terrain, std::int32_t x, std::int32_t y) const;
    };
}
