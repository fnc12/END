#pragma once

#include <string>

namespace end_editor::agent {

    // A category of the map's triggers (map_trigger_categories) and how many triggers it holds.
    struct TriggerCategory {
        std::string name;
        int triggers = 0;
        bool purple = false;

        bool operator==(const TriggerCategory&) const = default;
    };
}
