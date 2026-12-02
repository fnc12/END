#pragma once

#include <cstdint>
#include <vector>

namespace etg {

    // The engine values of a program's link requests, in their order (END-TRIGGERS-DESIGN.md 5.1):
    // rebuilt at every load, never saved or cached.
    struct Links {
        std::vector<std::int32_t> values;

        bool operator==(const Links&) const = default;
    };
}
