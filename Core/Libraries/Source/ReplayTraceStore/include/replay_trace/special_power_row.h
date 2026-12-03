#pragma once

// The table "special_powers": A special power fired (SpecialPowerModule::triggerSpecialPower; players and AI alike).

#include <cstdint>
#include <optional>
#include <string>

namespace replay_trace {

    struct SpecialPowerRow {
        std::int64_t sequence = 0;

        std::int64_t frame = 0;

        std::int64_t objectID = 0;

        std::string specialPower;

        std::optional<std::int64_t> x;

        std::optional<std::int64_t> y;

        bool operator==(const SpecialPowerRow&) const = default;
    };
}
