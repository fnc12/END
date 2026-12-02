#include "agent/json/map_properties_json.h"

#include <nlohmann/json.hpp>

namespace end_editor::agent {

    void to_json(Json& json, const WorldInfoValue& worldInfoValue) {
        json = Json::object();
        json["key"] = worldInfoValue.key;
        json["type"] = worldInfoValue.type;
        json["value"] = worldInfoValue.value;
    }

    void from_json(const Json& json, WorldInfoValue& worldInfoValue) {
        json.at("key").get_to(worldInfoValue.key);
        json.at("type").get_to(worldInfoValue.type);
        json.at("value").get_to(worldInfoValue.value);
    }

    void to_json(Json& json, const MapProperties& mapProperties) {
        json = Json::object();
        json["map_name"] = mapProperties.mapName;
        json["list_name"] = mapProperties.listName;
        json["list_name_source"] = mapProperties.listNameSource;
        json["start_positions"] = mapProperties.startPositions;
        json["purple"] = mapProperties.purple;
        json["world_info"] = mapProperties.worldInfo;
    }

    void from_json(const Json& json, MapProperties& mapProperties) {
        json.at("map_name").get_to(mapProperties.mapName);
        json.at("list_name").get_to(mapProperties.listName);
        json.at("list_name_source").get_to(mapProperties.listNameSource);
        json.at("start_positions").get_to(mapProperties.startPositions);
        json.at("purple").get_to(mapProperties.purple);
        json.at("world_info").get_to(mapProperties.worldInfo);
    }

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
