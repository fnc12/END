#include "agent/json/map_properties_json.h"

#include <nlohmann/json.hpp>

namespace end_editor::agent {

    void to_json(Json& json, const MapString& mapString) {
        json = Json::object();
        json["label"] = mapString.label;
        json["text"] = mapString.text;
        json["game_label"] = mapString.gameLabel;
        json["used_by"] = mapString.usedBy;
    }

    void from_json(const Json& json, MapString& mapString) {
        json.at("label").get_to(mapString.label);
        json.at("text").get_to(mapString.text);
        json.at("game_label").get_to(mapString.gameLabel);
        json.at("used_by").get_to(mapString.usedBy);
    }
}
