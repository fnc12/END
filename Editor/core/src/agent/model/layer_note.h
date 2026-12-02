#pragma once

#include <string>

namespace end_editor::agent {

    // An error or a warning about the map's own objects.
    struct LayerNote {
        std::string object;
        std::string level;
        std::string text;

        bool operator==(const LayerNote&) const = default;
    };
}
