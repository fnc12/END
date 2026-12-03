#pragma once

// The table "objects": An object that came into the world: its type, owner and position when the trace first named it (in the frame it was created; an object inside another, container_id, has the position of its container).

#include <cstdint>
#include <optional>

namespace replay_trace {

    struct ObjectRow {
        std::int64_t objectID = 0;

        std::int64_t sequence = 0;

        std::int64_t frame = 0;

        std::int64_t typeID = 0;

        std::optional<std::int64_t> playerIndex;

        std::int64_t x = 0;

        std::int64_t y = 0;

        std::optional<std::int64_t> producerID;

        std::optional<std::int64_t> containerID;

        bool underConstruction = false;

        bool operator==(const ObjectRow&) const = default;
    };
}
