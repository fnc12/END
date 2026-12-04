#pragma once

#include <string>

namespace end_editor::agent {

    // GET /terrain/textures[?search=<text>]
    struct GetTerrainTextures {
        std::string search;
    };
}
