#pragma once

#include "heights/ramp_end.h"
#include "terrain/map_terrain.h"
#include "terrain/terrain_rectangle.h"

#include <cstdint>
#include <optional>

namespace end_editor {

    // WorldBuilder's RampTool::applyRamp in integers (1/16 world units): the rectangle `width` world
    // units wide along the line from one end to the other (BuildRectFromSegmentAndWidth), and every sample
    // strictly inside it (PointInsideRect2D) gets the height of the line where it is (the start's height
    // plus u of the way to the end's, ShortestDistancePointToSegment2D), cut down to a whole step like
    // the tool's (UnsignedByte)(height / MAP_HEIGHT_SCALE).
    class TerrainRamp {
      public:
        // The ground's height at a point, bilinear over the samples (like groundHeight), 1/16 world units.
        std::int64_t groundSixteenths(const MapTerrain& terrain, float x, float y) const;

        // The samples and cells the ramp may change; none when it misses the map or has no length.
        std::optional<TerrainRectangle>
        reach(const MapTerrain& terrain, const RampEnd& startRampEnd, const RampEnd& endRampEnd, float width) const;

        // Returns the samples it set.
        std::int64_t
        apply(MapTerrain& terrain, const RampEnd& startRampEnd, const RampEnd& endRampEnd, float width) const;
    };
}
