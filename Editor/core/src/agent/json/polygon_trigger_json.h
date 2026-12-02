#pragma once

#include "agent/json/json.h"
#include "agent/model/polygon_trigger.h"

// GET /map/polygons, GET /map/polygons/<id>.
namespace end_editor::agent {

    void to_json(Json& json, const PolygonTrigger& polygonTrigger);

    void from_json(const Json& json, PolygonTrigger& polygonTrigger);
}
