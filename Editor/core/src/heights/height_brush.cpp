#include "heights/height_brush.h"

#include "heights/brush_falloff.h"
#include "terrain/integer_math.h"
#include "terrain/terrain_height_writer.h"

#include <algorithm>

namespace end_editor {

    namespace {
        // A height within the height map's range (K_MIN_HEIGHT, K_MAX_HEIGHT).
        std::uint8_t clampHeight(std::int64_t height) {
            return std::uint8_t(std::clamp<std::int64_t>(height, 0, 255));
        }

        // floor(weight x value + 0.5), the weight in 1/65536.
        std::int64_t weighted(std::int64_t weight, std::int64_t value) {
            return floorDivide(weight * value + BrushFalloff::fullWeight / 2, BrushFalloff::fullWeight);
        }
    }

    void HeightBrush::begin(const MapTerrain& terrain, HeightTool heightTool, HeightStroke& heightStroke) const {
        heightStroke = HeightStroke{};
        heightStroke.heightTool = heightTool;
        heightStroke.original = terrain.heights;
        heightStroke.passability = terrain.cellCliffState;
        if (heightTool == HeightTool::smooth) {
            heightStroke.rates.assign(terrain.heights.size(), 0);
            heightStroke.pressed = terrain.heights;
        }
    }

    void HeightBrush::extent(const HeightToolState& heightToolState,
                             HeightTool heightTool,
                             std::int32_t& sub,
                             std::int32_t& add) const {
        auto brushWidth = heightToolState.width;
        if (heightTool == HeightTool::plateau) {
            // BrushTool::mouseMoved: the feather on both sides, and one sample more on each.
            if (heightToolState.feather > 0) {
                brushWidth += 2 * heightToolState.feather;
            }
            brushWidth += 2;
        } else if (heightTool != HeightTool::smooth && heightToolState.feather > 0) {
            // MoundTool::mouseMoved: the same, only with a feather ("for round brush").
            brushWidth += 2 * heightToolState.feather + 2;
        }
        sub = brushWidth / 2;
        add = brushWidth - sub;
    }

    TerrainRectangle HeightBrush::reach(const HeightToolState& heightToolState,
                                        HeightTool heightTool,
                                        std::int32_t centerX,
                                        std::int32_t centerY) const {
        std::int32_t sub = 0;
        std::int32_t add = 0;
        this->extent(heightToolState, heightTool, sub, add);
        return TerrainRectangle{centerX - sub - 1, centerY - sub - 1, centerX + add, centerY + add};
    }

    void HeightBrush::apply(MapTerrain& terrain,
                            const HeightToolState& heightToolState,
                            HeightStroke& heightStroke,
                            std::int32_t centerX,
                            std::int32_t centerY) const {
        const BrushFalloff brushFalloff;
        const TerrainHeightWriter terrainHeightWriter;
        const auto heightTool = heightStroke.heightTool;
        std::int32_t sub = 0;
        std::int32_t add = 0;
        this->extent(heightToolState, heightTool, sub, add);
        const auto x0 = std::max(centerX - sub, 0);
        const auto y0 = std::max(centerY - sub, 0);
        const auto x1 = std::min(centerX + add, terrain.width);
        const auto y1 = std::min(centerY + add, terrain.height);
        const auto originalAt = [&](std::int32_t x, std::int32_t y) {
            return std::int64_t(heightStroke.original.at(std::size_t(y) * std::size_t(terrain.width) + std::size_t(x)));
        };
        bool restartRates = false;
        for (auto x = x0; x < x1; ++x) {
            for (auto y = y0; y < y1; ++y) {
                const std::int64_t current = terrainHeightWriter.height(terrain, x, y);
                if (heightTool == HeightTool::raise || heightTool == HeightTool::lower) {
                    const auto weight = brushFalloff.blend(heightToolState.brushShape,
                                                           centerX,
                                                           centerY,
                                                           x,
                                                           y,
                                                           heightToolState.width,
                                                           heightToolState.feather);
                    const std::int64_t delta =
                        heightTool == HeightTool::raise ? heightToolState.strength : -heightToolState.strength;
                    terrainHeightWriter.setHeight(terrain, x, y, clampHeight(current + weighted(weight, delta)));
                } else if (heightTool == HeightTool::plateau) {
                    const auto weight = brushFalloff.blend(heightToolState.brushShape,
                                                           centerX,
                                                           centerY,
                                                           x,
                                                           y,
                                                           heightToolState.width,
                                                           heightToolState.feather);
                    const auto original = originalAt(x, y);
                    const std::int64_t target = heightToolState.target;
                    auto height = original + weighted(weight, target - original);
                    if (target > original) {
                        height = std::max(height, current);
                    } else {
                        height = std::min(height, current);
                    }
                    terrainHeightWriter.setHeight(terrain, x, y, clampHeight(height));
                } else if (heightTool == HeightTool::smooth) {
                    const auto weight =
                        brushFalloff
                            .blend(heightToolState.brushShape, centerX, centerY, x, y, heightToolState.width, 0);
                    if (weight <= 0) {
                        continue;
                    }
                    auto& rate = heightStroke.rates.at(std::size_t(y) * std::size_t(terrain.width) + std::size_t(x));
                    auto newRate = std::int64_t(rate) +
                                   std::int64_t(weight) * heightToolState.smoothRate * 5 / BrushFalloff::fullWeight;
                    if (newRate > 255) {
                        newRate = 255;
                        restartRates = true;
                    }
                    rate = std::uint8_t(newRate);
                    // The average around it, read from the heights at the press; FeatherTool takes the
                    // samples off the map from sample 1 on the west and south, the last on the east and north.
                    const auto radius = std::clamp(heightToolState.smoothRadius, 1, 5);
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
                    const auto original = originalAt(x, y);
                    // floor(original x (1 - rate / 255) + average x rate / 255 + 0.5)
                    const auto height =
                        floorDivide(2 * (original * (255 - newRate) + average * newRate) + 255, 2 * 255);
                    terrainHeightWriter.setHeight(terrain, x, y, clampHeight(height));
                }
            }
        }
        if (restartRates) {
            std::fill(heightStroke.rates.begin(), heightStroke.rates.end(), std::uint8_t(0));
            heightStroke.original = terrain.heights;
        }
        heightStroke.lastCenterX = centerX;
        heightStroke.lastCenterY = centerY;
    }
}
