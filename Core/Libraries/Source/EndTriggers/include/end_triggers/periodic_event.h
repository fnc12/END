#pragma once

#include <cstdint>

namespace etg {

    // time.every(seconds): on every logic frame that is a multiple of the period (not frame 0); the
    // seconds became frames at compile time.
    struct PeriodicEvent {
        std::uint32_t periodFrames = 1;

        bool operator==(const PeriodicEvent&) const = default;
    };
}
