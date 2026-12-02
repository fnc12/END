#pragma once

#include <string>

namespace end_editor::agent {

    // GET /map/objects[?template=<name>]
    struct GetMapObjects {
        std::string templateName;  // "" all
    };
}
