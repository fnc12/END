#pragma once

// The table "money": A player's cash every -replayTraceMoney frames, with what was deposited and withdrawn since its previous row (only players whose money moved).

#include <cstdint>

namespace replay_trace {

    struct MoneyRow {
        std::int64_t sequence = 0;

        std::int64_t frame = 0;

        std::int64_t playerIndex = 0;

        std::int64_t cash = 0;

        std::int64_t deposited = 0;

        std::int64_t withdrawn = 0;

        bool operator==(const MoneyRow&) const = default;
    };
}
