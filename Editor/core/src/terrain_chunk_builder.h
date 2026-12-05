#pragma once

#include "map_scene.h"
#include "terrain/map_blend_tile.h"
#include "terrain/map_terrain.h"
#include "terrain_atlas_layout.h"

namespace end_editor {

    // Builds one terrain chunk of the view (terrainChunkCells x terrainChunkCells cells from x0, y0) from
    // the terrain and the atlas's layout: each cell its four vertices with atlas coordinates and blend
    // weights (WorldHeightMap::getUVForTileIndex, getAlphaUVData), the diagonal turned like HeightMap.cpp.
    // buildMapScene builds every chunk with it when a map opens; the core builds again the chunks an edit
    // changed.
    class TerrainChunkBuilder {
      public:
        // `missingTiles` counts the cells whose tiles are of no texture class.
        TerrainChunk build(const MapTerrain& terrain,
                           const TerrainAtlasLayout& atlasLayout,
                           int x0,
                           int y0,
                           int& missingTiles) const;

      private:
        int height(const MapTerrain& terrain, int x, int y) const;

        // Atlas corners (cell corner order: (x,y), (x+1,y), (x+1,y+1), (x,y+1)) of the piece of `tile` the
        // cell shows. Returns true when the corners were stretched for a cliff.
        bool tileCorners(const MapTerrain& terrain,
                         const TerrainAtlasLayout& atlasLayout,
                         int& missingTiles,
                         int cell,
                         int tile,
                         float out[4][2]) const;

        // Per-corner weight of a blend tile and whether the cell's diagonal must turn so the weights
        // interpolate along the blend.
        void blendCorners(const MapBlendTile& blend, float alpha[4], bool& flip) const;

        void addCell(const MapTerrain& terrain,
                     const TerrainAtlasLayout& atlasLayout,
                     int& missingTiles,
                     TerrainChunk& chunk,
                     int x,
                     int y) const;
    };
}
