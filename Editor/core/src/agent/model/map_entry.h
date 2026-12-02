#pragma once

#include <string>

namespace end_editor::agent {

    // A map the editor can open (the maps table): GET /maps.
    struct MapEntry {
        std::string path;
        std::string name;
        std::string source;

        bool operator==(const MapEntry&) const = default;
    };
}
