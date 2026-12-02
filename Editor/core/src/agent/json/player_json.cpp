#include "agent/json/player_json.h"

#include <nlohmann/json.hpp>

namespace end_editor::agent {

    void to_json(Json& json, const Player& player) {
        json = Json::object();
        json["name"] = player.name;
        json["display_name"] = player.displayName;
        json["team"] = player.team;
        json["neutral"] = player.neutral;
        json["start"] = player.start;
    }

    void from_json(const Json& json, Player& player) {
        json.at("name").get_to(player.name);
        json.at("display_name").get_to(player.displayName);
        json.at("team").get_to(player.team);
        json.at("neutral").get_to(player.neutral);
        json.at("start").get_to(player.start);
    }
}
