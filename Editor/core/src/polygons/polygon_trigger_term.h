#pragma once

#include <string>

namespace end_editor {

    // One engine term of the polygon triggers and its "?" help (the store's polygon_trigger_terms).
    struct PolygonTriggerTerm {
        std::string term;  // "polygon_trigger", "area", "water", "river", "river_start", "layer", "id"
        std::string title;  // what the UI calls it
        std::string help;  // what it is in the engine, in plain words, and where it comes from

        bool operator==(const PolygonTriggerTerm&) const = default;
    };
}
