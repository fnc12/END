#include "agent/json/map_object_json.h"

#include <nlohmann/json.hpp>

namespace end_editor::agent {

    void to_json(Json& json, const MapObject& mapObject) {
        json = Json::object();
        json["id"] = mapObject.id;
        json["template"] = mapObject.templateName;
        json["kind"] = mapObject.kind;
        json["x"] = mapObject.x;
        json["y"] = mapObject.y;
        json["z"] = mapObject.z;
        json["height"] = mapObject.height;
        json["angle"] = mapObject.angle;
        json["owner"] = mapObject.owner;
        json["flags"] = mapObject.flags;
        json["start"] = mapObject.start;
        json["side"] = mapObject.side;
        json["hidden"] = mapObject.hidden;
    }

    void from_json(const Json& json, MapObject& mapObject) {
        json.at("id").get_to(mapObject.id);
        json.at("template").get_to(mapObject.templateName);
        json.at("kind").get_to(mapObject.kind);
        json.at("x").get_to(mapObject.x);
        json.at("y").get_to(mapObject.y);
        json.at("z").get_to(mapObject.z);
        json.at("height").get_to(mapObject.height);
        json.at("angle").get_to(mapObject.angle);
        json.at("owner").get_to(mapObject.owner);
        json.at("flags").get_to(mapObject.flags);
        json.at("start").get_to(mapObject.start);
        json.at("side").get_to(mapObject.side);
        json.at("hidden").get_to(mapObject.hidden);
    }

    void to_json(Json& json, const MapObjectProperty& mapObjectProperty) {
        json = Json::object();
        json["key"] = mapObjectProperty.key;
        json["type"] = mapObjectProperty.type;
        json["value"] = mapObjectProperty.value;
    }

    void from_json(const Json& json, MapObjectProperty& mapObjectProperty) {
        json.at("key").get_to(mapObjectProperty.key);
        json.at("type").get_to(mapObjectProperty.type);
        json.at("value").get_to(mapObjectProperty.value);
    }

    void to_json(Json& json, const MapObjectDetail& mapObjectDetail) {
        json = mapObjectDetail.mapObject;
        json["properties"] = mapObjectDetail.mapObjectProperties;
    }

    void from_json(const Json& json, MapObjectDetail& mapObjectDetail) {
        json.get_to(mapObjectDetail.mapObject);
        json.at("properties").get_to(mapObjectDetail.mapObjectProperties);
    }
}
