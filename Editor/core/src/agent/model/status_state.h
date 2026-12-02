#pragma once

#include <cstdint>
#include <string>

namespace end_editor::agent {

    // The store's status row as an answer's "state" carries it ("status").
    struct StatusState {
        std::string state;
        std::string message;
        std::string gameDir;
        std::int64_t objectCount = 0;
        std::int64_t revision = 0;

        bool operator==(const StatusState&) const = default;
    };
}
