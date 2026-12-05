#pragma once

#include <cstdint>

namespace end_editor {

    // Integer arithmetic of the terrain tools (END-TERRAIN-EDITOR-DESIGN.md 3.1, "Deterministic tools"):
    // the same command text gives the same map bytes on every platform and compiler, so the tools
    // compute in integers (positions in 1/16 world units, weights in 1/65536) with these roundings.

    // floor(numerator / denominator) for a positive denominator (C++ division truncates towards 0).
    std::int64_t floorDivide(std::int64_t numerator, std::int64_t denominator);

    // floor(sqrt(value)) of a value >= 0, exactly.
    std::int64_t integerSquareRoot(std::int64_t value);

    // A world coordinate in 1/16 world units, the nearest one (std::llround: halves away from 0).
    std::int64_t sixteenths(double worldUnits);
}
