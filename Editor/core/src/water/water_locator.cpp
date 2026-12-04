#include "water/water_locator.h"

#include <algorithm>
#include <cmath>

namespace end_editor {

    bool WaterLocator::pointInTrigger(const MapPolygon& mapPolygon, std::int32_t x, std::int32_t y) const {
        const auto& points = mapPolygon.points;
        if (points.empty()) {
            return false;
        }
        // updateBounds: the outline's rectangle.
        auto lowX = points.front().at(0);
        auto lowY = points.front().at(1);
        auto highX = lowX;
        auto highY = lowY;
        for (const auto& point: points) {
            lowX = std::min(lowX, point.at(0));
            lowY = std::min(lowY, point.at(1));
            highX = std::max(highX, point.at(0));
            highY = std::max(highY, point.at(1));
        }
        if (x < lowX || y < lowY || x > highX || y > highY) {
            return false;
        }
        bool inside = false;
        for (std::size_t i = 0; i < points.size(); ++i) {
            const auto& first = points.at(i);
            const auto& second = points.at((i + 1) % points.size());
            if (first.at(1) == second.at(1)) {
                continue;  // horizontal lines are ignored
            }
            if (first.at(1) < y && second.at(1) < y) {
                continue;
            }
            if (first.at(1) >= y && second.at(1) >= y) {
                continue;
            }
            if (first.at(0) < x && second.at(0) < x) {
                continue;
            }
            // The edge crosses the ray from the point to +x.
            const std::int32_t dy = second.at(1) - first.at(1);
            const std::int32_t dx = second.at(0) - first.at(0);
            const float intersectionX = float(first.at(0)) + float(dx * (y - first.at(1))) / float(dy);
            if (intersectionX >= float(x)) {
                inside = !inside;
            }
        }
        return inside;
    }

    float WaterLocator::waterHeight(const MapPolygon& mapPolygon) const {
        if (mapPolygon.points.empty()) {
            return 0;
        }
        return float(mapPolygon.points.front().at(2));
    }

    const MapPolygon* WaterLocator::waterAt(const std::vector<MapPolygon>& mapPolygons, float x, float y) const {
        const auto wholeX = std::int32_t(std::floor(x + 0.5f));
        const auto wholeY = std::int32_t(std::floor(y + 0.5f));
        const MapPolygon* found = nullptr;
        float waterZ = 0;
        for (const auto& mapPolygon: mapPolygons) {
            if (!mapPolygon.water || mapPolygon.points.empty()) {
                continue;
            }
            if (this->pointInTrigger(mapPolygon, wholeX, wholeY) && this->waterHeight(mapPolygon) >= waterZ) {
                waterZ = this->waterHeight(mapPolygon);
                found = &mapPolygon;
            }
        }
        return found;
    }
}
