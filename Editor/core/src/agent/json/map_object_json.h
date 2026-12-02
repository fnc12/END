#pragma once

#include "agent/json/json.h"
#include "agent/model/map_object.h"
#include "agent/model/map_object_detail.h"
#include "agent/model/map_object_property.h"

// GET /map/objects and /map/objects/<id>.
namespace end_editor::agent {

    void to_json(Json& json, const MapObject& mapObject);

    void from_json(const Json& json, MapObject& mapObject);

    void to_json(Json& json, const MapObjectProperty& mapObjectProperty);

    void from_json(const Json& json, MapObjectProperty& mapObjectProperty);

    // The object's fields, then "properties".
    void to_json(Json& json, const MapObjectDetail& mapObjectDetail);

    void from_json(const Json& json, MapObjectDetail& mapObjectDetail);
}
