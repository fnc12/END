#pragma once

// The table "upgrades": A player upgrade completed (player_index) or an object got an upgrade (object_id).

#include <cstdint>
#include <optional>
#include <string>

namespace replay_trace {

    struct UpgradeRow {
        std::int64_t sequence = 0;

        std::int64_t frame = 0;

        std::optional<std::int64_t> playerIndex;

        std::optional<std::int64_t> objectID;

        std::string upgrade;

        bool operator==(const UpgradeRow&) const = default;
    };
}
