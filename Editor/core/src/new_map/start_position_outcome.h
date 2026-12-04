#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // What a start position edit did: whether it changed something, the note the user sees (`error` when
    // it was refused) and the waypoint it placed or moved last (0 none).
    struct StartPositionOutcome {
        bool done = false;
        std::string note;
        bool error = false;
        std::int64_t waypoint = 0;

        bool operator==(const StartPositionOutcome&) const = default;
    };
}
