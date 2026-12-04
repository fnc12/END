#pragma once

#include "map_file.h"

#include <vector>

namespace end_editor {

    // Which water a point of the map is in, as the game decides it (TerrainLogic::getWaterHandle and
    // isUnderwater): the point is rounded to whole units (REAL_TO_INT_FLOOR(x + 0.5)); of the water areas
    // whose outline holds it (PolygonTrigger::pointInTrigger, its bounds first), the one with the
    // highest height (the z of point 0), from 0 up, the later one on a tie; the point is under water
    // when the ground there is below that height. So the coast is where the ground rises above the
    // water's height, not the outline. Grid water (a WaveGuide) is not modeled.
    class WaterLocator {
      public:
        // The water area at a point, nullptr when none holds it.
        const MapPolygon* waterAt(const std::vector<MapPolygon>& mapPolygons, float x, float y) const;

        // PolygonTrigger::pointInTrigger for a whole-unit point.
        bool pointInTrigger(const MapPolygon& mapPolygon, std::int32_t x, std::int32_t y) const;

        // The height of a water area (the z of its first point; 0 with none, as getWaterHeight).
        float waterHeight(const MapPolygon& mapPolygon) const;
    };
}
