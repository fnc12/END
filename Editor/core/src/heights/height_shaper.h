#pragma once

#include "heights/height_mode.h"
#include "terrain/map_terrain.h"
#include "terrain/terrain_rectangle.h"
#include "terrain/terrain_shape.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace end_editor {

    // The shape commands of the heights (END-TERRAIN-EDITOR-DESIGN.md 4.2), what an AI uses: the same
    // rules as WorldBuilder's brushes over a shape in world units, in integers (integer_math.h). A
    // sample takes its weight from how far it is from the shape (full inside, then less over `feather`
    // world units); each sample set goes through TerrainHeightWriter (its cells' passability by the rule).
    class HeightShaper {
      public:
        // The samples and cells a shape with a feather may change (none when it misses the map).
        std::optional<TerrainRectangle>
        reach(const MapTerrain& terrain, const TerrainShape& terrainShape, float feather) const;

        // terrain.height: `steps` the value in height steps; the samples it set.
        std::int64_t height(MapTerrain& terrain,
                            const TerrainShape& terrainShape,
                            HeightMode heightMode,
                            std::int32_t steps,
                            float feather) const;

        // terrain.smooth: every sample inside the shape takes `rate` / 255 of the average of the (2 radius
        // + 1)^2 samples around it (FeatherTool's formula, one application at that rate).
        std::int64_t
        smooth(MapTerrain& terrain, const TerrainShape& terrainShape, std::int32_t rate, std::int32_t radius) const;

        // The samples of a grid's rectangle (x0, y0 to the last point, world units).
        std::optional<TerrainRectangle> gridReach(const MapTerrain& terrain,
                                                  float x0,
                                                  float y0,
                                                  float spacing,
                                                  std::int32_t columns,
                                                  std::int32_t rows) const;

        // terrain.heights: every sample inside the grid gets the height interpolated (bilinear) from the
        // four grid values around it (world units, row by row from the south).
        std::int64_t grid(MapTerrain& terrain,
                          float x0,
                          float y0,
                          float spacing,
                          std::int32_t columns,
                          std::int32_t rows,
                          const std::vector<float>& values) const;

        // The world position of a sample in 1/16 world units.
        std::int64_t sampleX(const MapTerrain& terrain, std::int32_t x) const;

        std::int64_t sampleY(const MapTerrain& terrain, std::int32_t y) const;

      private:
        // The samples between two positions in 1/16 world units, clipped to the map; false when none.
        bool samplesBetween(const MapTerrain& terrain,
                            std::int64_t x0,
                            std::int64_t y0,
                            std::int64_t x1,
                            std::int64_t y1,
                            TerrainRectangle& samples) const;
    };
}
