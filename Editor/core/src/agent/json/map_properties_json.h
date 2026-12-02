#pragma once

#include "agent/json/json.h"
#include "agent/model/map_properties.h"
#include "agent/model/map_string.h"
#include "agent/model/world_info_value.h"

// GET /map/properties, GET /map/strings.
namespace end_editor::agent {

    void to_json(Json& json, const WorldInfoValue& worldInfoValue);

    void from_json(const Json& json, WorldInfoValue& worldInfoValue);

    void to_json(Json& json, const MapProperties& mapProperties);

    void from_json(const Json& json, MapProperties& mapProperties);

    void to_json(Json& json, const MapString& mapString);

    void from_json(const Json& json, MapString& mapString);
}
