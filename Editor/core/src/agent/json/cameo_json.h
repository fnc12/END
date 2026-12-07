#pragma once

#include "agent/json/json.h"
#include "agent/model/map_cameo.h"

// The open map's ModelCameo pictures: GET /map/cameos/<image>.
namespace end_editor::agent {

    void to_json(Json& json, const MapCameo& mapCameo);

    void from_json(const Json& json, MapCameo& mapCameo);
}
