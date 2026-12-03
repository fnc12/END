#pragma once

// The table "owner_changes": The controlling player of an object changed (capture, defection).

#include <cstdint>
#include <optional>

namespace replay_trace {

    struct OwnerChangeRow {
        std::int64_t sequence = 0;

        std::int64_t frame = 0;

        std::int64_t objectID = 0;

        std::optional<std::int64_t> oldPlayerIndex;

        std::optional<std::int64_t> newPlayerIndex;

        bool operator==(const OwnerChangeRow&) const = default;
    };
}
