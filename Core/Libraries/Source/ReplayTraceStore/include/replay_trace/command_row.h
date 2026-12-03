#pragma once

// The table "commands": A network command of a human player from the replay, as the logic ran it: its GameMessage type without MSG_ and its arguments decoded as text.

#include <cstdint>
#include <string>

namespace replay_trace {

    struct CommandRow {
        std::int64_t sequence = 0;

        std::int64_t frame = 0;

        std::int64_t playerIndex = 0;

        std::string commandType;

        std::string arguments;

        bool operator==(const CommandRow&) const = default;
    };
}
