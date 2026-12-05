#pragma once

#include "terrain/map_terrain.h"
#include "textures/cliff_corners.h"

#include <cstdint>
#include <vector>

namespace end_editor {

    class TexturePainter;

    // WorldBuilder's cliff texture rules on one map's BlendTileData (WorldHeightMapEdit.cpp: doCliffAdjustment,
    // updateForAdjacentCliffs, updateFlatCellForAdjacentCliffs, adjustForTiling, addCliffInfo), with the same
    // order of work and the same float arithmetic, in the units the file holds (EA's 2048-pixel atlas of
    // 64-pixel tiles: a cell is 1/64 of it). A steep cell (two corners more than 12 height steps apart, 7.5
    // world units: STRETCH_LIMIT / 2 over a cell) gets texture coordinates stretched along its slope, so the
    // texture does not smear down a cliff; its neighbours' coordinates are matched so the stretched cells join,
    // and flat cells between stretched ones take coordinates that join them. The engine draws a cell with its
    // cliff info when the info's tile is of the cell's texture class (WorldHeightMap::getUVData).
    // Not copied from WorldBuilder: its uninitialized length of the north neighbour (a stretched cell's
    // neighbours are queued longest edge first; the north one's edge is u2 - u3, v2 - v3 as its comment says)
    // and a division by zero in updateForAdjacentCliffs (an edge of no u span gets no "vertical edge" fix
    // instead of a NaN); the inverse square root is the exact one (WorldBuilder had Intel's x87 estimate).
    class CliffTextureMapper {
      public:
        // `texturePainter` works on `terrain` (its texture classes, and the indices it writes).
        CliffTextureMapper(MapTerrain& terrain, TexturePainter& texturePainter);

        // doCliffAdjustment: from the cell, every cell of its texture class (its base tile, or the tile
        // blended over it) reached through steep cells gets its cliff info, side by side; the flat cells
        // around them get coordinates matching theirs; then the region's v is centered on the class's
        // texture. False when the cell shows no texture class of the map.
        bool adjust(std::int32_t x, std::int32_t y);

        // updateFlatCellForAdjacentCliffs: a flat cell of the class next to stretched cells of it takes
        // coordinates that join theirs (when two or more of its corners are given by them). `processed`:
        // the cells doCliffAdjustment did (only those count), empty when painting (every neighbour of the
        // class counts, and a cell stretched for another class is left).
        void updateFlatCell(std::int32_t x,
                            std::int32_t y,
                            std::int32_t textureClass,
                            const std::vector<std::uint8_t>& processed);

        // Whether a cliff info was not added because the table was full (NUM_CLIFF_INFO).
        bool cliffInfosFull() const;

      private:
        // updateForAdjacentCliffs: the new cell's corners moved onto those of its processed neighbours.
        void updateForAdjacentCliffs(std::int32_t x,
                                     std::int32_t y,
                                     const std::vector<std::uint8_t>& processed,
                                     CliffCorners& cliffCorners) const;

        // adjustForTiling: the u of the corners moved by the class's width so they stay on its texture; true
        // when they fit, else the corners are pushed to its edge (and `mutant` when that squeezes a triangle).
        bool adjustForTiling(CliffCorners& cliffCorners, float textureWidth) const;

        // usMatch: two u are close enough (or one is at the texture's edge and the other far from it).
        bool usMatch(float firstU, float secondU) const;

        // addCliffInfo: a new record (the unused slot 0 first when the table is empty); 0 when full.
        std::int32_t addCliffInfo(const CliffCorners& cliffCorners);

        CliffCorners cornersOf(std::int32_t cliffInfo) const;

        std::size_t cellOf(std::int32_t x, std::int32_t y) const;

        MapTerrain& terrain;
        TexturePainter& texturePainter;
        bool tooManyCliffInfos = false;
    };
}
