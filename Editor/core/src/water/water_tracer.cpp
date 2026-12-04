#include "water/water_tracer.h"

#include "map_file.h"

#include <algorithm>
#include <cmath>

namespace end_editor {

    namespace {
        // WaterTool.cpp's mapZtoHeight: the height of a sample, a little above it. The argument is an
        // UnsignedByte there, so a difference of two samples wraps the same way.
        float heightOf(std::uint8_t mapZ) {
            return float(mapZ) * mapHeightScale + 0.01f;
        }

        // WorldHeightMap::getHeight: the sample at (x, y), 0 when the index is outside the data (an
        // index past a row's end is the next row's start, as there).
        std::uint8_t sampleAt(const MapTerrain& mapTerrain, std::int32_t x, std::int32_t y) {
            const auto index = std::int64_t(y) * mapTerrain.width + x;
            if (index < 0 || index >= std::int64_t(mapTerrain.heights.size())) {
                return 0;
            }
            return mapTerrain.heights.at(std::size_t(index));
        }

        // ICoord3D's Int += Real: the sum truncated toward zero.
        std::int32_t truncated(float value) {
            return std::int32_t(value);
        }

        // Tool::getCenterIndex for a width of 1 and getCellIndexFromCoord: the sample under the point,
        // clamped to the map.
        std::array<std::int32_t, 2> centerIndex(const MapTerrain& mapTerrain, PolygonPoint at) {
            auto x = std::int32_t(std::floor(at.x / mapXYFactor)) + mapTerrain.border;
            auto y = std::int32_t(std::floor(at.y / mapXYFactor)) + mapTerrain.border;
            x = std::clamp(x, 0, mapTerrain.width - 1);
            y = std::clamp(y, 0, mapTerrain.height - 1);
            return {x, y};
        }
    }

    bool WaterTracer::wetAt(const MapTerrain& mapTerrain, PolygonPoint at, std::int32_t waterHeight) const {
        if (!std::isfinite(at.x) || !std::isfinite(at.y) || mapTerrain.width < 2 || mapTerrain.height < 2) {
            return false;
        }
        const auto [i, j] = centerIndex(mapTerrain, at);
        if (i >= mapTerrain.width - 1 || j >= mapTerrain.height - 1) {
            return false;
        }
        return !(float(waterHeight) < heightOf(sampleAt(mapTerrain, i, j)));
    }

    std::vector<WaterTracer::Point>
    WaterTracer::trace(const MapTerrain& mapTerrain, PolygonPoint at, std::int32_t waterHeight) const {
        std::vector<Point> points;
        if (!this->wetAt(mapTerrain, at, waterHeight)) {
            return points;
        }
        const auto water = float(waterHeight);
        const auto height = [&](std::int32_t x, std::int32_t y) {
            return sampleAt(mapTerrain, x, y);
        };
        const auto dry = [&](std::int32_t x, std::int32_t y) {
            return water < heightOf(height(x, y));
        };
        const auto wet = [&](std::int32_t x, std::int32_t y) {
            return water > heightOf(height(x, y));
        };
        const auto samplesX = mapTerrain.width;
        const auto samplesY = mapTerrain.height;
        const auto border = float(mapTerrain.border) * mapXYFactor;
        auto [i, j] = centerIndex(mapTerrain, at);

        // Move left till we find an edge.
        while (i > 0) {
            --i;
            if (dry(i, j)) {
                break;
            }
        }

        bool bottom = true;  // bottom left is dry, bottom right wet
        bool right = false;  // right top is wet, right bottom dry
        bool left = false;  // left bottom wet, left top dry
        bool top = false;  // top left wet, top right dry
        std::int32_t startX = -1;
        std::int32_t startY = -1;
        bool firstTime = true;
        int pointLimit = 3000;  // in case it gets lost
        int pointCount = 0;
        const auto addPoint = [&](Point added) {
            // From the height map's corner to the playable area's.
            added.at(0) = truncated(float(added.at(0)) - border);
            added.at(1) = truncated(float(added.at(1)) - border);
            points.push_back(added);
        };
        while (pointLimit > 0) {
            if (pointCount > 2 && i == startX && j == startY) {
                break;
            }
            --pointLimit;
            Point point{truncated(float(i) * mapXYFactor), truncated(float(j) * mapXYFactor), waterHeight};
            const auto sampleHeight = height(i, j);
            if (bottom) {
                bottom = false;
                if (water < heightOf(sampleHeight)) {
                    const float dx =
                        (heightOf(height(i, j)) - water) / heightOf(std::uint8_t(height(i, j) - height(i + 1, j)));
                    point.at(0) = truncated(float(point.at(0)) + dx * mapXYFactor);
                    const bool topLeftDry = dry(i, j + 1);
                    const bool topRightDry = dry(i + 1, j + 1);
                    if (topRightDry) {
                        ++i;
                        left = true;
                    } else if (topLeftDry) {
                        if (j < samplesY - 2) {
                            ++j;
                            bottom = true;
                        } else {
                            auto borderPoint = point;
                            point.at(1) = truncated(float(point.at(1)) + mapXYFactor);
                            addPoint(borderPoint);
                            left = true;
                            ++i;
                        }
                    } else {
                        if (i > 0) {
                            --i;
                            right = true;
                        } else {
                            ++j;
                            bottom = true;
                        }
                    }
                } else {
                    left = true;
                    while (j < samplesY - 2 && wet(i, j + 1)) {
                        ++j;
                    }
                    point.at(1) = truncated(float(j) * mapXYFactor);
                    if (wet(i, j + 1)) {
                        point.at(1) = truncated(float(j + 1) * mapXYFactor);
                    } else {
                        continue;
                    }
                }
            } else if (left) {
                left = false;
                if (water < heightOf(height(i, j + 1))) {
                    const float dy =
                        (water - heightOf(height(i, j))) / heightOf(std::uint8_t(height(i, j + 1) - height(i, j)));
                    point.at(1) = truncated(float(point.at(1)) + dy * mapXYFactor);
                    const bool bottomRightDry = dry(i + 1, j);
                    const bool topRightDry = dry(i + 1, j + 1);
                    if (bottomRightDry) {
                        --j;
                        top = true;
                    } else if (topRightDry) {
                        if (i < samplesX - 2) {
                            ++i;
                            left = true;
                        } else {
                            auto borderPoint = point;
                            point.at(0) = truncated(float(point.at(0)) + mapXYFactor);
                            addPoint(borderPoint);
                            top = true;
                            --j;
                        }
                    } else {
                        if (j < samplesY - 1) {
                            ++j;
                            bottom = true;
                        } else {
                            ++i;
                            left = true;
                        }
                    }
                } else {
                    point.at(1) = truncated(float(j + 1) * mapXYFactor);
                    while (i < samplesX - 2 && wet(i + 1, j + 1)) {
                        ++i;
                    }
                    top = true;
                    point.at(0) = truncated(float(i) * mapXYFactor);
                    if (wet(i + 1, j + 1)) {
                        point.at(0) = truncated(float(i + 1) * mapXYFactor);
                    } else {
                        continue;
                    }
                }
            } else if (right) {
                right = false;
                point.at(0) = truncated(float(i + 1) * mapXYFactor);
                if (water < heightOf(height(i + 1, j))) {
                    const float dy = (heightOf(height(i + 1, j)) - water) /
                                     heightOf(std::uint8_t(height(i + 1, j) - height(i + 1, j + 1)));
                    point.at(1) = truncated(float(point.at(1)) + dy * mapXYFactor);
                    const bool bottomLeftDry = dry(i, j);
                    const bool topLeftDry = dry(i, j + 1);
                    if (topLeftDry) {
                        ++j;
                        bottom = true;
                    } else if (bottomLeftDry) {
                        if (i > 0) {
                            --i;
                            right = true;
                        } else {
                            auto borderPoint = point;
                            point.at(0) = truncated(float(point.at(0)) - mapXYFactor);
                            addPoint(borderPoint);
                            bottom = true;
                            ++j;
                        }
                    } else {
                        if (j > 0) {
                            --j;
                            top = true;
                        } else {
                            --i;
                            right = true;
                        }
                    }
                } else {
                    while (i > 0 && wet(i, j)) {
                        --i;
                    }
                    bottom = true;
                    point.at(0) = truncated(float(i) * mapXYFactor);
                    if (water < heightOf(height(i, j))) {
                        continue;
                    }
                }
            } else if (top) {
                top = false;
                point.at(1) = truncated(float(j + 1) * mapXYFactor);
                if (water < heightOf(height(i + 1, j + 1))) {
                    const float dx = (water - heightOf(height(i, j + 1))) /
                                     heightOf(std::uint8_t(height(i + 1, j + 1) - height(i, j + 1)));
                    point.at(0) = truncated(float(point.at(0)) + dx * mapXYFactor);
                    const bool bottomLeftDry = dry(i, j);
                    const bool bottomRightDry = dry(i + 1, j);
                    if (bottomLeftDry) {
                        --i;
                        right = true;
                    } else if (bottomRightDry) {
                        if (j > 0) {
                            --j;
                            top = true;
                        } else {
                            auto borderPoint = point;
                            point.at(1) = truncated(float(point.at(1)) - mapXYFactor);
                            addPoint(borderPoint);
                            --i;
                            right = true;
                        }
                    } else {
                        if (i < samplesX - 2) {
                            ++i;
                            left = true;
                        } else {
                            --j;
                            top = true;
                        }
                    }
                } else {
                    while (j > 0 && wet(i + 1, j)) {
                        --j;
                    }
                    right = true;
                    point.at(1) = truncated(float(j + 1) * mapXYFactor);
                    if (wet(i, j)) {
                        point.at(1) = truncated(float(j) * mapXYFactor);
                    } else {
                        continue;
                    }
                    point.at(0) = truncated(float(i + 1) * mapXYFactor);
                }
            } else {
                break;  // WorldBuilder's "Logic error": no side to go on from
            }
            addPoint(point);
            ++pointCount;
            if (firstTime) {
                startX = i;
                startY = j;
                firstTime = false;
            }
        }
        return points;
    }

    std::vector<WaterTracer::Point> WaterTracer::adjustSpacing(const std::vector<Point>& points, float spacing) const {
        std::vector<Point> spaced;
        if (points.empty()) {
            return spaced;
        }
        spaced.reserve(points.size());
        float spacingLeft = spacing;
        spaced.push_back(points.front());
        bool currentPointAdded = true;
        for (std::size_t i = 0; i + 1 < points.size(); ++i) {
            auto currentPoint = points.at(i);
            const auto& nextPoint = points.at(i + 1);
            float dx = float(nextPoint.at(0) - currentPoint.at(0));
            float dy = float(nextPoint.at(1) - currentPoint.at(1));
            float length = std::sqrt(dx * dx + dy * dy);
            if (length > 4 * mapXYFactor && length > 2 * spacing) {
                if (!currentPointAdded) {
                    spaced.push_back(currentPoint);
                } else {
                    spaced.back() = currentPoint;
                }
                spaced.push_back(nextPoint);
                currentPointAdded = true;
                spacingLeft = spacing;
            } else if (spacingLeft > length) {
                spacingLeft -= length;
            } else {
                while (length >= spacingLeft) {
                    const float factor = spacingLeft / length;
                    currentPoint.at(0) = truncated(float(currentPoint.at(0)) + dx * factor);
                    currentPoint.at(1) = truncated(float(currentPoint.at(1)) + dy * factor);
                    spaced.push_back(currentPoint);
                    currentPointAdded = false;
                    dx = float(nextPoint.at(0) - currentPoint.at(0));
                    dy = float(nextPoint.at(1) - currentPoint.at(1));
                    length -= spacingLeft;
                    spacingLeft = spacing;
                }
                spacingLeft -= length;
                if (length < mapXYFactor / 2) {
                    currentPointAdded = true;
                }
            }
        }
        return spaced;
    }

    std::vector<WaterTracer::Point>
    WaterTracer::fill(const MapTerrain& mapTerrain, PolygonPoint at, std::int32_t waterHeight, float spacing) const {
        const auto points = this->trace(mapTerrain, at, waterHeight);
        if (points.size() <= 2) {
            return points;
        }
        return this->adjustSpacing(points, spacing);
    }
}
