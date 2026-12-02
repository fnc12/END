#pragma once

#include <string>

namespace end_editor::agent {

    // GET /maps[?search=<text>]
    struct GetMaps {
        std::string search;
    };
}
