#pragma once

#include <string>

namespace end_editor::agent {

    // The map layer's row: its counts, the last edit's message, map.ini and map.str as they will
    // be written.
    struct LayerSummary {
        int objectCount = 0;
        int errors = 0;
        int warnings = 0;
        bool edited = false;
        std::string message;
        std::string mapIni;
        std::string mapStr;

        bool operator==(const LayerSummary&) const = default;
    };
}
