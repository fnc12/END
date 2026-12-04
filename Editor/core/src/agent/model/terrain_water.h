#pragma once

#include <cstdint>
#include <string>

namespace end_editor::agent {

    // The water at a point of GET /map/terrain/at, as the game finds it (TerrainLogic::getWaterHandle,
    // isUnderwater; water/water_locator.h): the water area whose outline holds the point (the highest
    // where several do), its height, and whether the ground there is below it (under water).
    struct TerrainWater {
        std::int64_t id = 0;
        std::string name;
        bool river = false;
        double height = 0;
        bool underwater = false;

        bool operator==(const TerrainWater&) const = default;
    };
}
