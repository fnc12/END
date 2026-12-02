#pragma once

#include "agent/model/map_object.h"
#include "agent/model/map_object_property.h"

#include <vector>

namespace end_editor::agent {

    // GET /map/objects/<id>: the object with its properties.
    struct MapObjectDetail {
        MapObject mapObject;
        std::vector<MapObjectProperty> mapObjectProperties;

        bool operator==(const MapObjectDetail&) const = default;
    };
}
