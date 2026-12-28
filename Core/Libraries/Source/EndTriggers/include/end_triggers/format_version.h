#pragma once

#include <cstdint>

namespace etg {

    // The format version of the trigger text (the "etg N" line) this library writes for a new set. 2: object,
    // position and fixed variables (variable object X = no_object(), variable position P = waypoint("Home"),
    // variable fixed F = 1.5) and decimal literals.
    inline constexpr std::uint32_t formatVersion = 2;

    // The oldest format version this library still reads. Every version up to formatVersion is read as it was
    // written (a text keeps its version and prints back byte for byte); a later version only adds what an earlier
    // one refused, so an older text means the same in this build.
    inline constexpr std::uint32_t oldestFormatVersion = 1;
}
