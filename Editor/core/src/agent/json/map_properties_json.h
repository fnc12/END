#pragma once

#include "agent/json/json.h"
#include "agent/model/map_string.h"

// GET /map/strings.
namespace end_editor::agent {

    void to_json(Json& json, const MapString& mapString);

    void from_json(const Json& json, MapString& mapString);
}
