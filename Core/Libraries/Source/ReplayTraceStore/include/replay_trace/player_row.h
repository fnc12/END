#pragma once

// The table "players": A player of the game (ThePlayerList: player index, PlayerTemplate, the game slot).

#include <cstdint>
#include <optional>
#include <string>

namespace replay_trace {

    struct PlayerRow {
        std::int64_t playerIndex = 0;

        std::string name;

        std::string side;

        std::string playerTemplate;

        bool human = false;

        std::optional<std::string> difficulty;

        std::optional<std::int64_t> slot;

        std::optional<std::int64_t> team;

        std::optional<std::int64_t> startPosition;

        std::optional<std::int64_t> color;

        bool local = false;

        bool observer = false;

        bool operator==(const PlayerRow&) const = default;
    };
}
