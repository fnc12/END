#pragma once

#include <string>

namespace end_editor::agent {

    // A property of a placed object (map_object_properties): its key, type and value as text.
    struct MapObjectProperty {
        std::string key;
        std::string type;
        std::string value;

        bool operator==(const MapObjectProperty&) const = default;
    };
}
