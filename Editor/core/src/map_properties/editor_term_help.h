#pragma once

#include "map_properties/editor_term_row.h"

#include <vector>

namespace end_editor {

    // The "?" help of the map's properties and its strings (the store's editor_terms), checked
    // against MapCache::addMap and GameTextManager.
    class EditorTermHelp {
      public:
        std::vector<EditorTermRow> terms() const;
    };
}
