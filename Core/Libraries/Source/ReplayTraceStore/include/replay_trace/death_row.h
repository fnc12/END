#pragma once

// The table "deaths": An object died (Object::onDie): where, whose, the killer object and player, the DeathType.

#include <cstdint>
#include <optional>
#include <string>

namespace replay_trace {

    struct DeathRow {
        std::int64_t objectID = 0;

        std::int64_t sequence = 0;

        std::int64_t frame = 0;

        std::optional<std::int64_t> playerIndex;

        std::int64_t x = 0;

        std::int64_t y = 0;

        std::optional<std::int64_t> killerObjectID;

        std::optional<std::int64_t> killerPlayerIndex;

        std::string deathType;

        bool operator==(const DeathRow&) const = default;
    };
}
