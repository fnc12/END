#pragma once

#include <string>

namespace end_editor::client {

    // How far the map being opened is (0..1) and what the core is doing, read while it loads.
    struct MapProgress {
        double progress = 0;
        std::string message;
    };
}
