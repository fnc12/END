#pragma once

#include <string>

namespace end_editor::agent {

    // GET /map/cameos/<image>: that ModelCameo block of the open map drawn as the game draws it, as a PNG.
    struct GetMapCameo {
        std::string imageName;  // percent decoded
    };
}
