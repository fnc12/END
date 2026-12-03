#pragma once

#include "terrain/map_terrain.h"

#include <cstdint>

namespace end_editor {

    // The passability bits of BlendTileData (MapTerrain::cellCliffState) and the engine's rule that
    // makes them from heights (WorldHeightMap.cpp): a cell is a cliff, impassable, when the highest and
    // the lowest of its four corners differ by more than PATHFIND_CLIFF_SLOPE_LIMIT_F (9.8) world
    // units. The game's cliff test is the stored bit (W3DTerrainLogic::isCliffCell -> getCliffState),
    // not the rule: WorldBuilder can paint a bit by hand.
    class CliffRule {
      public:
        // (width + 7) / 8: the bytes of one row of bits (m_flipStateWidth).
        std::int32_t rowBytes(const MapTerrain& terrain) const;

        // getCliffState: false outside the map or when the map has no bits.
        bool cliffState(const MapTerrain& terrain, std::int32_t x, std::int32_t y) const;

        // setCliffState: nothing outside the map.
        void setCliffState(MapTerrain& terrain, std::int32_t x, std::int32_t y, bool state) const;

        // What the rule says for the cell from the heights of its corners.
        bool isCliffFromHeights(const MapTerrain& terrain, std::int32_t x, std::int32_t y) const;

        // setCellCliffFlagFromHeights: the cell's bit from the rule.
        void setCellCliffFlagFromHeights(MapTerrain& terrain, std::int32_t x, std::int32_t y) const;

        // initCliffFlagsFromHeights: every cell's bit from the rule (maps before BlendTileData version 7).
        void initCliffFlagsFromHeights(MapTerrain& terrain) const;
    };
}
