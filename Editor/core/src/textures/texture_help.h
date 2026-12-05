#pragma once

#include "map_properties/editor_term_row.h"
#include "terrain/terrain_type.h"

#include <cstdint>
#include <string>
#include <vector>

namespace end_editor {

    // The "?" help of the texture tools and of the terms of the texture palette (the store's editor_terms,
    // subject "terrain"), checked against WorldHeightMap, TerrainTypes.cpp, BuildAssistant and
    // WorldBuilder's TileTool, FloodFillTool, EyedropperTool and AutoEdgeOutTool; and the "?" of one
    // Terrain.ini type (terrain_textures.help).
    class TextureHelp {
      public:
        std::vector<EditorTermRow> terms() const;

        // What the type is, in words: its Class, BlendEdges, RestrictConstruction and its tiles.
        std::string typeHelp(const TerrainType& terrainType, std::int32_t tiles, std::int32_t tileWidth) const;
    };
}
