#pragma once

// The table "movements": -replayTracePositions: a unit that is on its way somewhere (its AI moves it or waits for a
// path) or is blocked, at each position frame: where it is, where it goes (its goal, its path's end, its victim), its AI state and how long it is blocked.
// For questions like "did this unit stand at the shore with a move order" (positions alone show only what moved).

#include <cstdint>
#include <optional>
#include <string>

namespace replay_trace {

    struct MovementRow {
        std::int64_t frame = 0;

        std::int64_t objectID = 0;

        std::int64_t x = 0;

        std::int64_t y = 0;

        std::optional<std::int64_t> goalX;

        std::optional<std::int64_t> goalY;

        std::optional<std::int64_t> pathEndX;

        std::optional<std::int64_t> pathEndY;

        std::optional<std::int64_t> victimID;

        std::string aiState;

        std::int64_t moving = 0;

        std::int64_t blockedFrames = 0;

        std::int64_t stuck = 0;

        bool operator==(const MovementRow&) const = default;
    };
}
