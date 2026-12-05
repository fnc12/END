#pragma once

#include "terrain/map_blend_tile.h"
#include "terrain/map_terrain.h"
#include "terrain/terrain_cell_layer.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace end_editor {

    // WorldBuilder's texture rules on one map's BlendTileData (WorldHeightMapEdit.cpp): which texture
    // class a cell shows, the tile a class has at a cell, painting a cell, and the edge blends
    // (blendTile, blendSpecificTiles, findOrCreateBlendTile, autoBlendOut, blendToThisClass), with the
    // same order of work so a map painted here gets the blend tiles WorldBuilder's would. A texture class
    // is the position of the map's first class of its name (WorldBuilder compares global classes, one per
    // name). Every per-cell index it writes drops the cell's TerrainIndexRepair of that layer. The custom
    // blend edges (edgeClass) are not made (decision 8: later): every blend is an alpha blend.
    class TexturePainter {
      public:
        // `use3WayTerrainBlends`: GameData's Use3WayTerrainBlends (the engine's default 1): a blend over a
        // cell that has one goes into the extra layer.
        TexturePainter(MapTerrain& terrain, bool use3WayTerrainBlends);

        // The map's texture classes changed (one was added): what textureClassOfTile reads again.
        void refreshClasses();

        // getTextureClassFromNdx: the class whose tiles hold the tile index, -1 none.
        std::int32_t textureClassOfTile(std::int32_t tileIndex) const;

        // getTextureClass: the class of the cell's base tile; -1 outside the map, or when `baseClass` is
        // false and the cell is blended.
        std::int32_t textureClass(std::int32_t x, std::int32_t y, bool baseClass) const;

        // getTileNdxForClass for a class the map has: firstTile + (x / 2) % width + width * ((y / 2) % width),
        // its quarter by x & 1 and y & 1.
        std::int32_t tileIndexForClass(std::int32_t x, std::int32_t y, std::int32_t textureClass) const;

        // setTileNdx: the cell shows the class's tile, without blends or cliff stretching.
        void setTileIndex(std::int32_t x, std::int32_t y, std::int32_t textureClass);

        // setTileNdx with singleTile (WorldBuilder's Tile tool, a brush one cell wide): setTileIndex, then the
        // cell takes texture coordinates joining stretched cliff cells of the class next to it
        // (updateFlatCellForAdjacentCliffs).
        void setSingleTileIndex(std::int32_t x, std::int32_t y, std::int32_t textureClass);

        // getTexClassNeighbors: of the 8 cells around (clamped to the map's edge), how many show the class
        // unblended (`total`) and how many of those share a side (`sides`).
        void neighbors(std::int32_t x, std::int32_t y, std::int32_t textureClass, int& sides, int& total) const;

        // autoBlendOut: the region of the cell's class around it (8-connected, unblended cells) grows over
        // foreign cells it nearly surrounds, then every foreign cell at its edge is blended towards it.
        // `region` (width x height, may be empty) gets the region's cells marked. Nothing when the cell is
        // blended.
        void autoBlendOut(std::int32_t x, std::int32_t y, std::vector<std::uint8_t>& region);

        // blendToThisClass: the cell blended from its neighbours of the class (a corner, a side, or two
        // sides as a long diagonal).
        void blendToThisClass(std::int32_t x, std::int32_t y, std::int32_t textureClass);

        // blendTile: the cell blended from the source cell's texture (when that would not be the cell's own
        // tile again).
        void blendTile(std::int32_t x, std::int32_t y, std::int32_t sourceX, std::int32_t sourceY);

        // blendSpecificTiles: the blend's shape from where the source cell is, into the cell's blend layer
        // (or its extra layer when it has a blend and 3-way blends are on).
        void blendSpecificTiles(std::int32_t x,
                                std::int32_t y,
                                std::int32_t sourceX,
                                std::int32_t sourceY,
                                std::int32_t currentTileIndex,
                                std::int32_t blendTileIndex,
                                bool longDiagonal);

        // findOrCreateBlendTile: an identical record of the table, or a new one; -1 when the tile is of no
        // class or the table is full (blendTilesFull() then says so).
        std::int32_t findOrCreateBlendTile(const MapBlendTile& mapBlendTile);

        // Whether a blend was not made because the table was full (WorldBuilder's m_warnTooManyBlend).
        bool blendTilesFull() const {
            return this->tooManyBlendTiles;
        }

        // The per-cell indices, written with the repair of that cell's layer dropped.
        void setBlendTileIndex(std::size_t cell, std::int32_t value);

        void setExtraBlendTileIndex(std::size_t cell, std::int32_t value);

        void setCliffInfoIndex(std::size_t cell, std::int32_t value);

      private:
        std::size_t cellOf(std::int32_t x, std::int32_t y) const;

        void dropRepair(TerrainCellLayer terrainCellLayer, std::size_t cell);

        MapTerrain& terrain;
        bool use3WayTerrainBlends = true;
        // Tile number (tile index >> 2) -> texture class, -1 none.
        std::vector<std::int32_t> tileClasses;
        bool tooManyBlendTiles = false;
    };
}
