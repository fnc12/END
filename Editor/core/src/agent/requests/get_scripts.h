#pragma once

#include <string>

namespace end_editor::agent {

    // GET /map/scripts[?search=<text>]: players, groups, scripts (no lines).
    struct GetScripts {
        std::string search;  // "" all; else the scripts whose name, comments or lines have it
    };
}
