#include "agent/json/layer_json.h"

#include <nlohmann/json.hpp>

namespace end_editor::agent {

    void to_json(Json& json, const LayerSummary& layerSummary) {
        json = Json::object();
        json["object_count"] = layerSummary.objectCount;
        json["errors"] = layerSummary.errors;
        json["warnings"] = layerSummary.warnings;
        json["edited"] = layerSummary.edited;
        json["message"] = layerSummary.message;
        json["map_ini"] = layerSummary.mapIni;
        json["map_str"] = layerSummary.mapStr;
    }

    void from_json(const Json& json, LayerSummary& layerSummary) {
        json.at("object_count").get_to(layerSummary.objectCount);
        json.at("errors").get_to(layerSummary.errors);
        json.at("warnings").get_to(layerSummary.warnings);
        json.at("edited").get_to(layerSummary.edited);
        json.at("message").get_to(layerSummary.message);
        json.at("map_ini").get_to(layerSummary.mapIni);
        json.at("map_str").get_to(layerSummary.mapStr);
    }

    void to_json(Json& json, const LayerWeapon& layerWeapon) {
        json = Json::object();
        json["slot"] = layerWeapon.slot;
        json["weapon"] = layerWeapon.weapon;
        json["map_weapon"] = layerWeapon.mapWeapon;
        if (layerWeapon.damage) {
            json["damage"] = *layerWeapon.damage;
        }
    }

    void from_json(const Json& json, LayerWeapon& layerWeapon) {
        json.at("slot").get_to(layerWeapon.slot);
        json.at("weapon").get_to(layerWeapon.weapon);
        json.at("map_weapon").get_to(layerWeapon.mapWeapon);
        layerWeapon.damage.reset();
        if (json.contains("damage")) {
            layerWeapon.damage = json.at("damage").get<double>();
        }
    }

    void to_json(Json& json, const CommandSetButton& commandSetButton) {
        json = Json::object();
        json["slot"] = commandSetButton.slot;
        json["button"] = commandSetButton.button;
    }

    void from_json(const Json& json, CommandSetButton& commandSetButton) {
        json.at("slot").get_to(commandSetButton.slot);
        json.at("button").get_to(commandSetButton.button);
    }

    void to_json(Json& json, const LayerObject& layerObject) {
        json = Json::object();
        json["name"] = layerObject.name;
        json["layer"] = layerObject.layer;
        json["parent"] = layerObject.parent;
        json["display_text"] = layerObject.displayText;
        json["model"] = layerObject.model;
        json["command_set"] = layerObject.commandSet;
        json["build_cost"] = layerObject.buildCost;
        json["build_time"] = layerObject.buildTime;
        json["scale"] = layerObject.scale;
        json["tint"] = layerObject.tint;
        json["max_health"] = layerObject.maxHealth;
        json["armor"] = layerObject.armor;
        json["map_changed"] = layerObject.mapChanged;
        json["changed_slots"] = layerObject.changedSlots;
        json["weapons"] = layerObject.layerWeapons;
        json["buttons"] = layerObject.commandSetButtons;
    }

    void from_json(const Json& json, LayerObject& layerObject) {
        json.at("name").get_to(layerObject.name);
        json.at("layer").get_to(layerObject.layer);
        json.at("parent").get_to(layerObject.parent);
        json.at("display_text").get_to(layerObject.displayText);
        json.at("model").get_to(layerObject.model);
        json.at("command_set").get_to(layerObject.commandSet);
        json.at("build_cost").get_to(layerObject.buildCost);
        json.at("build_time").get_to(layerObject.buildTime);
        json.at("scale").get_to(layerObject.scale);
        json.at("tint").get_to(layerObject.tint);
        json.at("max_health").get_to(layerObject.maxHealth);
        json.at("armor").get_to(layerObject.armor);
        json.at("map_changed").get_to(layerObject.mapChanged);
        json.at("changed_slots").get_to(layerObject.changedSlots);
        json.at("weapons").get_to(layerObject.layerWeapons);
        json.at("buttons").get_to(layerObject.commandSetButtons);
    }

    void to_json(Json& json, const LayerNote& layerNote) {
        json = Json::object();
        json["object"] = layerNote.object;
        json["level"] = layerNote.level;
        json["text"] = layerNote.text;
    }

    void from_json(const Json& json, LayerNote& layerNote) {
        json.at("object").get_to(layerNote.object);
        json.at("level").get_to(layerNote.level);
        json.at("text").get_to(layerNote.text);
    }

    void to_json(Json& json, const Layer& layer) {
        if (layer.layerSummary) {
            json = *layer.layerSummary;
        } else {
            json = Json::object();
        }
        json["objects"] = layer.layerObjects;
        json["notes"] = layer.layerNotes;
    }

    void from_json(const Json& json, Layer& layer) {
        layer.layerSummary.reset();
        if (json.contains("object_count")) {
            layer.layerSummary = json.get<LayerSummary>();
        }
        json.at("objects").get_to(layer.layerObjects);
        json.at("notes").get_to(layer.layerNotes);
    }
}
