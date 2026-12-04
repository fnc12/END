#pragma once

#include "map_properties/editor_term_row.h"

#include <vector>

namespace end_editor {

    // The "?" help of the New Map sheet and the start positions (the store's editor_terms, subject
    // "new_map"): what each setting is in the engine, checked against WorldHeightMap, WorldBuilder's New
    // dialog, MapCache, SidesList and GlobalData.
    class NewMapHelp {
      public:
        std::vector<EditorTermRow> terms() const;
    };
}
