#include "agent/json/polygon_trigger_json.h"

#include <nlohmann/json.hpp>

namespace end_editor::agent {

    void to_json(Json& json, const PolygonTrigger& polygonTrigger) {
        json = Json::object();
        json["id"] = polygonTrigger.id;
        json["name"] = polygonTrigger.name;
        json["kind"] = polygonTrigger.kind;
        json["water"] = polygonTrigger.water;
        json["river"] = polygonTrigger.river;
        json["river_start"] = polygonTrigger.riverStart;
        json["layer"] = polygonTrigger.layer;
        json["added"] = polygonTrigger.added;
        json["changed"] = polygonTrigger.changed;
        json["point_count"] = polygonTrigger.points.size();
        json["points"] = polygonTrigger.points;
    }

    void from_json(const Json& json, PolygonTrigger& polygonTrigger) {
        json.at("id").get_to(polygonTrigger.id);
        json.at("name").get_to(polygonTrigger.name);
        json.at("kind").get_to(polygonTrigger.kind);
        json.at("water").get_to(polygonTrigger.water);
        json.at("river").get_to(polygonTrigger.river);
        json.at("river_start").get_to(polygonTrigger.riverStart);
        json.at("layer").get_to(polygonTrigger.layer);
        json.at("added").get_to(polygonTrigger.added);
        json.at("changed").get_to(polygonTrigger.changed);
        json.at("points").get_to(polygonTrigger.points);
    }
}
