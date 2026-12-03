#pragma once

// The table "meta": One fact about the trace: format_version, engine_commit, replay, map, frames_per_second, options, end_frame, ...

#include <cstdint>
#include <string>

namespace replay_trace {

    struct MetaRow {
        std::string key;

        std::string value;

        bool operator==(const MetaRow&) const = default;
    };
}
