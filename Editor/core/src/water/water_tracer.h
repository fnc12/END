#pragma once

#include "polygons/commands/polygon_point.h"
#include "terrain/map_terrain.h"

#include <array>
#include <cstdint>
#include <vector>

namespace end_editor {

    // WorldBuilder's water fill (WaterTool::fillTheArea and adjustSpacing, WB/WaterTool.cpp:197-536):
    // from the sample under a ground point it walks west to the first sample above the water, then
    // follows the line where the water height meets the terrain around the wet ground, cell by cell
    // (each step looks at the four corners of a cell and turns where they are dry), with the crossing
    // put between two samples by their heights; along the map's edge it runs on the edge. The points
    // are whole world units from the playable area's corner, each at the water height. Then the
    // points are thinned to about `spacing` units apart, WorldBuilder's spacing option.
    //
    // The engine's numbers are kept: a sample is dry when the water height is below its height + 0.01
    // (mapZtoHeight), a height map read outside its samples gives 0 (WorldHeightMap::getHeight),
    // coordinates are truncated to whole units as ICoord3D does, at most 3000 steps.
    class WaterTracer {
      public:
        using Point = std::array<std::int32_t, 3>;

        // The traced outline of the water around `at` (world units) at `waterHeight`, thinned to
        // `spacing`. Empty when `at` is off the map or the ground there is above the water; fewer than
        // three points when the trace found no area (WorldBuilder then makes none).
        std::vector<Point>
        fill(const MapTerrain& mapTerrain, PolygonPoint at, std::int32_t waterHeight, float spacing) const;

        // The outline before thinning.
        std::vector<Point> trace(const MapTerrain& mapTerrain, PolygonPoint at, std::int32_t waterHeight) const;

        // adjustSpacing: the points of an outline about `spacing` apart (long straight runs keep their
        // two ends).
        std::vector<Point> adjustSpacing(const std::vector<Point>& points, float spacing) const;

        // Whether the ground under `at` is under water of `waterHeight` (where a fill can start).
        bool wetAt(const MapTerrain& mapTerrain, PolygonPoint at, std::int32_t waterHeight) const;
    };
}
