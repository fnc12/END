#pragma once

#include "game_files.h"
#include "terrain/map_terrain.h"
#include "terrain_atlas.h"
#include "end_model/texture.h"

#include <cstdint>

namespace end_editor {

    // Builds the open map's terrain texture for the view (what the engine's TerrainTex does with the map's
    // texture classes): each class's image from Art/Terrain (by Terrain.ini), shelf-packed with a wrapped
    // border, a placeholder for tiles of no class, and each source tile's average color (the preview's,
    // WorldHeightMap::getTerrainColorAt). buildMapScene uses it when a map opens; the core again when the
    // map's texture classes change (a texture painted for the first time).
    class TerrainAtlasBuilder {
      public:
        TerrainAtlas build(const MapTerrain& terrain, const GameFiles& files) const;

      private:
        end_model::Image placeholder(std::uint32_t size) const;
    };
}
