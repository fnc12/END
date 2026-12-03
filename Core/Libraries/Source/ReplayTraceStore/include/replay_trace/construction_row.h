#pragma once

// The table "constructions": The construction of a structure completed (Player::onStructureConstructionComplete).

#include <cstdint>

namespace replay_trace {

    struct ConstructionRow {
        std::int64_t sequence = 0;

        std::int64_t frame = 0;

        std::int64_t objectID = 0;

        bool operator==(const ConstructionRow&) const = default;
    };
}
