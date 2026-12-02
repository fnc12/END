#pragma once

#include "agent/json/json.h"
#include "agent/model/command_set_button.h"
#include "agent/model/layer.h"
#include "agent/model/layer_note.h"
#include "agent/model/layer_object.h"
#include "agent/model/layer_summary.h"
#include "agent/model/layer_weapon.h"

// GET /map/layer: the map's own objects, its map.ini and map.str, notes.
namespace end_editor::agent {

    void to_json(Json& json, const LayerSummary& layerSummary);

    void from_json(const Json& json, LayerSummary& layerSummary);

    // "damage" only when it has one.
    void to_json(Json& json, const LayerWeapon& layerWeapon);

    void from_json(const Json& json, LayerWeapon& layerWeapon);

    void to_json(Json& json, const CommandSetButton& commandSetButton);

    void from_json(const Json& json, CommandSetButton& commandSetButton);

    void to_json(Json& json, const LayerObject& layerObject);

    void from_json(const Json& json, LayerObject& layerObject);

    void to_json(Json& json, const LayerNote& layerNote);

    void from_json(const Json& json, LayerNote& layerNote);

    // The summary's fields (when there is one), then "objects" and "notes".
    void to_json(Json& json, const Layer& layer);

    void from_json(const Json& json, Layer& layer);
}
