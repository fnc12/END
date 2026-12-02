#pragma once

#include <cstdint>

namespace end_editor::agent {

    // A connection of the agent server (libhv's io id): what a reply is sent to.
    using ConnectionId = std::uint32_t;
}
