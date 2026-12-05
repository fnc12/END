#include "heights/height_shaper.h"

#include "heights/brush_falloff.h"
#include "terrain/integer_math.h"
#include "terrain/shape_distance.h"
#include "terrain/terrain_height_writer.h"

#include <algorithm>

namespace end_editor {

    namespace {
        // A sample is 10 world units (MAP_XY_FACTOR), 160 in 1/16.
        constexpr std::int64_t sampleSixteenths = 160;
        // A height step is 0.625 world units (MAP_HEIGHT_SCALE), 10 in 1/16.
        constexpr std::int64_t stepSixteenths = 10;

        std::uint8_t clampHeight(std::int64_t height) {
            return std::uint8_t(std::clamp<std::int64_t>(height, 0, 255));
        }

        // floor(weight x value + 0.5), the weight in 1/65536.
        std::int64_t weighted(std::int64_t weight, std::int64_t value) {
            return floorDivide(weight * value + BrushFalloff::fullWeight / 2, BrushFalloff::fullWeight);
        }

        // The smallest whole number >= numerator / denominator (denominator > 0).
        std::int64_t ceilDivide(std::int64_t numerator, std::int64_t denominator) {
            return -floorDivide(-numerator, denominator);
        }
    }

    std::int64_t HeightShaper::sampleX(const MapTerrain& terrain, std::int32_t x) const {
        return std::int64_t(x - terrain.border) * sampleSixteenths;
    }

    std::int64_t HeightShaper::sampleY(const MapTerrain& terrain, std::int32_t y) const {
        return std::int64_t(y - terrain.border) * sampleSixteenths;
    }

    bool HeightShaper::samplesBetween(const MapTerrain& terrain,
                                      std::int64_t x0,
                                      std::int64_t y0,
                                      std::int64_t x1,
                                      std::int64_t y1,
                                      TerrainRectangle& samples) const {
        const auto first = [&](std::int64_t position, std::int32_t border) {
            return std::max<std::int64_t>(ceilDivide(position, sampleSixteenths) + border, 0);
        };
        const auto last = [&](std::int64_t position, std::int32_t border, std::int32_t size) {
            return std::min<std::int64_t>(floorDivide(position, sampleSixteenths) + border, size - 1);
        };
        const auto sampleX0 = first(x0, terrain.border);
        const auto sampleY0 = first(y0, terrain.border);
        const auto sampleX1 = last(x1, terrain.border, terrain.width);
        const auto sampleY1 = last(y1, terrain.border, terrain.height);
        if (sampleX0 > sampleX1 || sampleY0 > sampleY1) {
            return false;
        }
        samples = TerrainRectangle{std::int32_t(sampleX0),
                                   std::int32_t(sampleY0),
                                   std::int32_t(sampleX1 + 1),
                                   std::int32_t(sampleY1 + 1)};
        return true;
    }

    std::optional<TerrainRectangle>
    HeightShaper::reach(const MapTerrain& terrain, const TerrainShape& terrainShape, float feather) const {
        std::int64_t x0 = 0;
        std::int64_t y0 = 0;
        std::int64_t x1 = 0;
        std::int64_t y1 = 0;
        ShapeDistance().bounds(terrainShape, x0, y0, x1, y1);
        const auto margin = sixteenths(feather);
        TerrainRectangle samples;
        if (!this->samplesBetween(terrain, x0 - margin, y0 - margin, x1 + margin, y1 + margin, samples)) {
            return std::nullopt;
        }
        // The cells of a changed sample are it and those west and south of it.
        return TerrainRectangle{samples.x0 - 1, samples.y0 - 1, samples.x1, samples.y1};
    }

    std::int64_t HeightShaper::height(MapTerrain& terrain,
                                      const TerrainShape& terrainShape,
                                      HeightMode heightMode,
                                      std::int32_t steps,
                                      float feather) const {
        const auto terrainRectangle = this->reach(terrain, terrainShape, feather);
        if (!terrainRectangle) {
            return 0;
        }
        const ShapeDistance shapeDistance;
        const TerrainHeightWriter terrainHeightWriter;
        const auto featherWidth = sixteenths(feather);
        std::int64_t set = 0;
        for (auto y = terrainRectangle->y0 + 1; y < terrainRectangle->y1; ++y) {
            for (auto x = terrainRectangle->x0 + 1; x < terrainRectangle->x1; ++x) {
                const auto distance =
                    shapeDistance.distance(terrainShape, this->sampleX(terrain, x), this->sampleY(terrain, y));
                std::int64_t weight = 0;
                if (distance <= 0) {
                    weight = BrushFalloff::fullWeight;
                } else if (distance < featherWidth) {
                    weight = (featherWidth - distance) * BrushFalloff::fullWeight / featherWidth;
                }
                if (weight <= 0) {
                    continue;
                }
                const std::int64_t current = terrainHeightWriter.height(terrain, x, y);
                std::int64_t result = current;
                switch (heightMode) {
                    case HeightMode::set:
                        result = current + weighted(weight, steps - current);
                        break;
                    case HeightMode::raise:
                        result = current + weighted(weight, steps);
                        break;
                    case HeightMode::lower:
                        result = current - weighted(weight, steps);
                        break;
                    case HeightMode::atLeast:
                        result = std::max(current, current + weighted(weight, steps - current));
                        break;
                    case HeightMode::atMost:
                        result = std::min(current, current + weighted(weight, steps - current));
                        break;
                }
                terrainHeightWriter.setHeight(terrain, x, y, clampHeight(result));
                ++set;
            }
        }
        return set;
    }

    std::int64_t HeightShaper::smooth(MapTerrain& terrain,
                                      const TerrainShape& terrainShape,
                                      std::int32_t rate,
                                      std::int32_t radius) const {
        const auto terrainRectangle = this->reach(terrain, terrainShape, 0);
        if (!terrainRectangle) {
            return 0;
        }
        const ShapeDistance shapeDistance;
        const TerrainHeightWriter terrainHeightWriter;
        const auto original = terrain.heights;
        const auto originalAt = [&](std::int32_t x, std::int32_t y) {
            return std::int64_t(original.at(std::size_t(y) * std::size_t(terrain.width) + std::size_t(x)));
        };
        radius = std::clamp(radius, 1, 5);
        rate = std::clamp(rate, 0, 255);
        std::int64_t set = 0;
        for (auto y = terrainRectangle->y0 + 1; y < terrainRectangle->y1; ++y) {
            for (auto x = terrainRectangle->x0 + 1; x < terrainRectangle->x1; ++x) {
                if (shapeDistance.distance(terrainShape, this->sampleX(terrain, x), this->sampleY(terrain, y)) > 0) {
                    continue;
                }
                std::int64_t total = 0;
                std::int64_t samples = 0;
                for (auto aroundX = x - radius; aroundX < x + radius + 1; ++aroundX) {
                    for (auto aroundY = y - radius; aroundY < y + radius + 1; ++aroundY) {
                        auto sampleX = aroundX < 0 ? 1 : aroundX;
                        sampleX = std::min(sampleX, terrain.width - 1);
                        auto sampleY = aroundY < 0 ? 1 : aroundY;
                        sampleY = std::min(sampleY, terrain.height - 1);
                        total += originalAt(sampleX, sampleY);
                        ++samples;
                    }
                }
                const auto average = total / samples;
                const auto height = floorDivide(2 * (originalAt(x, y) * (255 - rate) + average * rate) + 255, 2 * 255);
                terrainHeightWriter.setHeight(terrain, x, y, clampHeight(height));
                ++set;
            }
        }
        return set;
    }

    std::optional<TerrainRectangle> HeightShaper::gridReach(const MapTerrain& terrain,
                                                            float x0,
                                                            float y0,
                                                            float spacing,
                                                            std::int32_t columns,
                                                            std::int32_t rows) const {
        const auto left = sixteenths(x0);
        const auto bottom = sixteenths(y0);
        const auto step = sixteenths(spacing);
        TerrainRectangle samples;
        if (!this->samplesBetween(terrain,
                                  left,
                                  bottom,
                                  left + step * (columns - 1),
                                  bottom + step * (rows - 1),
                                  samples)) {
            return std::nullopt;
        }
        return TerrainRectangle{samples.x0 - 1, samples.y0 - 1, samples.x1, samples.y1};
    }

    std::int64_t HeightShaper::grid(MapTerrain& terrain,
                                    float x0,
                                    float y0,
                                    float spacing,
                                    std::int32_t columns,
                                    std::int32_t rows,
                                    const std::vector<float>& values) const {
        const auto terrainRectangle = this->gridReach(terrain, x0, y0, spacing, columns, rows);
        if (!terrainRectangle) {
            return 0;
        }
        const TerrainHeightWriter terrainHeightWriter;
        const auto left = sixteenths(x0);
        const auto bottom = sixteenths(y0);
        const auto step = sixteenths(spacing);
        const auto valueAt = [&](std::int64_t column, std::int64_t row) {
            column = std::clamp<std::int64_t>(column, 0, columns - 1);
            row = std::clamp<std::int64_t>(row, 0, rows - 1);
            return sixteenths(values.at(std::size_t(row * columns + column)));
        };
        std::int64_t set = 0;
        for (auto y = terrainRectangle->y0 + 1; y < terrainRectangle->y1; ++y) {
            for (auto x = terrainRectangle->x0 + 1; x < terrainRectangle->x1; ++x) {
                const auto u = this->sampleX(terrain, x) - left;
                const auto v = this->sampleY(terrain, y) - bottom;
                const auto column = u / step;
                const auto row = v / step;
                const auto across = u - column * step;
                const auto up = v - row * step;
                const auto south = valueAt(column, row) * (step - across) + valueAt(column + 1, row) * across;
                const auto north = valueAt(column, row + 1) * (step - across) + valueAt(column + 1, row + 1) * across;
                // In 1/16 world units, rounded to the nearest step.
                const auto height = floorDivide(south * (step - up) + north * up, step * step);
                terrainHeightWriter.setHeight(terrain,
                                              x,
                                              y,
                                              clampHeight(floorDivide(height + stepSixteenths / 2, stepSixteenths)));
                ++set;
            }
        }
        return set;
    }
}
