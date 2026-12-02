#pragma once

#include <cstdint>

namespace etg {

    // Logic frames per second (the engine's LOGICFRAMES_PER_SECOND): a period in seconds becomes
    // frames at compile time.
    inline constexpr std::int32_t logicFramesPerSecond = 30;
}
