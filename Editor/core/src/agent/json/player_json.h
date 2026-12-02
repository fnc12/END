#pragma once

#include "agent/json/json.h"
#include "agent/model/player.h"

// GET /map/players.
namespace end_editor::agent {

    void to_json(Json& json, const Player& player);

    void from_json(const Json& json, Player& player);
}
