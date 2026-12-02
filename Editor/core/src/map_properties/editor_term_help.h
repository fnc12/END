#pragma once

#include "map_properties/editor_term_row.h"

#include <vector>

namespace end_editor {

    // The "?" help of the map's properties, its strings and the triggers' run order (the store's
    // editor_terms), checked against MapCache::addMap, GameTextManager and the END trigger VM.
    class EditorTermHelp {
      public:
        std::vector<EditorTermRow> terms() const;
    };
}
