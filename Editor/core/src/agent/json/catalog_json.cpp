#include "agent/json/catalog_json.h"

#include <nlohmann/json.hpp>

namespace end_editor::agent {

    void to_json(Json& json, const MapEntry& mapEntry) {
        json = Json::object();
        json["path"] = mapEntry.path;
        json["name"] = mapEntry.name;
        json["source"] = mapEntry.source;
    }

    void from_json(const Json& json, MapEntry& mapEntry) {
        json.at("path").get_to(mapEntry.path);
        json.at("name").get_to(mapEntry.name);
        json.at("source").get_to(mapEntry.source);
    }

    void to_json(Json& json, const TemplateEntry& templateEntry) {
        json = Json::object();
        json["name"] = templateEntry.name;
        json["side"] = templateEntry.side;
        json["kind_of"] = templateEntry.kindOf;
        json["editor_sorting"] = templateEntry.editorSorting;
        json["buildable"] = templateEntry.buildable;
        json["model"] = templateEntry.model;
    }

    void from_json(const Json& json, TemplateEntry& templateEntry) {
        json.at("name").get_to(templateEntry.name);
        json.at("side").get_to(templateEntry.side);
        json.at("kind_of").get_to(templateEntry.kindOf);
        json.at("editor_sorting").get_to(templateEntry.editorSorting);
        json.at("buildable").get_to(templateEntry.buildable);
        json.at("model").get_to(templateEntry.model);
    }
}
