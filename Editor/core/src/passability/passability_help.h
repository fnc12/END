#pragma once

#include "map_properties/editor_term_row.h"

#include <vector>

namespace end_editor {

    // The "?" help of the passability tool and its terms (the store's editor_terms, subject "terrain"), checked
    // against WorldHeightMap (getCliffState, setCellCliffFlagFromHeights), AIPathfind.cpp and WorldBuilder's
    // TileTool, TerrainMaterial and HeightMap.cpp's impassable view. The bit itself is HeightHelp's
    // "passability".
    class PassabilityHelp {
      public:
        std::vector<EditorTermRow> terms() const;
    };
}
