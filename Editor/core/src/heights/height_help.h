#pragma once

#include "map_properties/editor_term_row.h"

#include <vector>

namespace end_editor {

    // The "?" help of the height tools and their settings (the store's editor_terms, subject "terrain"):
    // what each is in the engine and in WorldBuilder, checked against WorldHeightMap, CliffRule and
    // WorldBuilder's MoundTool, BrushTool, FeatherTool and RampTool.
    class HeightHelp {
      public:
        std::vector<EditorTermRow> terms() const;
    };
}
