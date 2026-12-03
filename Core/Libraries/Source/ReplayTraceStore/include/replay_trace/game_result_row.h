#pragma once

// The table "game_results": A player was defeated or is victorious (VictoryConditions).

#include <cstdint>
#include <string>

namespace replay_trace {

    struct GameResultRow {
        std::int64_t sequence = 0;

        std::int64_t frame = 0;

        std::int64_t playerIndex = 0;

        std::string result;

        bool operator==(const GameResultRow&) const = default;
    };
}
