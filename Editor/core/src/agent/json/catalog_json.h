#pragma once

#include "agent/json/json.h"
#include "agent/model/map_entry.h"
#include "agent/model/template_entry.h"

// What the game data lists: GET /maps and /templates.
namespace end_editor::agent {

    void to_json(Json& json, const MapEntry& mapEntry);

    void from_json(const Json& json, MapEntry& mapEntry);

    void to_json(Json& json, const TemplateEntry& templateEntry);

    void from_json(const Json& json, TemplateEntry& templateEntry);
}
