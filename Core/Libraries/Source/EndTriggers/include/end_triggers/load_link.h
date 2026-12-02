#pragma once

#include <cstdint>

namespace etg {

    // r[target] = the linked value of a constant call (Links, rebuilt at every load): an area, an
    // object type, a player.
    struct LoadLink {
        std::uint32_t linkIndex = 0;
        std::uint32_t targetRegister = 0;

        bool operator==(const LoadLink&) const = default;
    };
}
