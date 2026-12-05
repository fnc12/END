#pragma once

#include "heights/brush_shape.h"
#include "polygons/commands/polygon_point.h"
#include "terrain/map_terrain.h"

#include <cstdint>

namespace end_editor {

    // WorldBuilder's brush (Tool.cpp) in integers: how much a sample takes of a brush application, full
    // inside half the width, then less over `feather` samples, and the sample the brush is centered on.
    class BrushFalloff {
      public:
        // The weight, 0..fullWeight (65536 = 1.0): Tool::calcRoundBlendFactor (with its CLOSE_ENOUGH of
        // 0.05 samples) or calcSquareBlendFactor, distances in 1/256 of a sample.
        std::int32_t blend(BrushShape brushShape,
                           std::int32_t centerX,
                           std::int32_t centerY,
                           std::int32_t x,
                           std::int32_t y,
                           std::int32_t width,
                           std::int32_t feather) const;

        // Tool::getCenterIndex: the sample under a ground point (an even width moves it half a cell, so
        // the brush is centered between samples), clamped to the map like getCellIndexFromCoord.
        void centerIndex(const MapTerrain& terrain,
                         const PolygonPoint& polygonPoint,
                         std::int32_t width,
                         std::int32_t& x,
                         std::int32_t& y) const;

        static constexpr std::int32_t fullWeight = 65536;
    };
}
