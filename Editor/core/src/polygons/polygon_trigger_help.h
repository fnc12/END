#pragma once

#include "polygons/polygon_trigger_term.h"

#include <vector>

namespace end_editor {

    // The "?" help of the polygon trigger terms the map view and the list show (AGENTS.md, "The
    // editor follows the engine"), checked against PolygonTrigger.cpp and its users.
    class PolygonTriggerHelp {
      public:
        std::vector<PolygonTriggerTerm> terms() const;
    };
}
