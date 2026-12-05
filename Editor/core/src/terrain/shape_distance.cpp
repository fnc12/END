#include "terrain/shape_distance.h"

#include "overloaded.h"
#include "terrain/integer_math.h"

#include <algorithm>
#include <cstdlib>
#include <limits>

namespace end_editor {

    std::int64_t ShapeDistance::segmentDistance(std::int64_t x,
                                                std::int64_t y,
                                                std::int64_t ax,
                                                std::int64_t ay,
                                                std::int64_t bx,
                                                std::int64_t by) const {
        const auto dx = bx - ax;
        const auto dy = by - ay;
        const auto px = x - ax;
        const auto py = y - ay;
        const auto lengthSquared = dx * dx + dy * dy;
        const auto dot = px * dx + py * dy;
        if (lengthSquared == 0 || dot <= 0) {
            return integerSquareRoot(px * px + py * py);
        }
        if (dot >= lengthSquared) {
            const auto qx = x - bx;
            const auto qy = y - by;
            return integerSquareRoot(qx * qx + qy * qy);
        }
        // |cross| / length: the height of the point over the segment.
        const auto cross = std::llabs(dx * py - dy * px);
        return cross / integerSquareRoot(lengthSquared);
    }

    std::int64_t ShapeDistance::distance(const TerrainShape& terrainShape, std::int64_t x, std::int64_t y) const {
        return std::visit(Overloaded{[&](const ShapeDisc& shapeDisc) {
                                         const auto dx = x - sixteenths(shapeDisc.x);
                                         const auto dy = y - sixteenths(shapeDisc.y);
                                         return std::max<std::int64_t>(integerSquareRoot(dx * dx + dy * dy) -
                                                                           sixteenths(shapeDisc.radius),
                                                                       0);
                                     },
                                     [&](const ShapeRectangle& shapeRectangle) {
                                         const auto dx = std::max<std::int64_t>(
                                             {sixteenths(shapeRectangle.x0) - x, 0, x - sixteenths(shapeRectangle.x1)});
                                         const auto dy = std::max<std::int64_t>(
                                             {sixteenths(shapeRectangle.y0) - y, 0, y - sixteenths(shapeRectangle.y1)});
                                         return integerSquareRoot(dx * dx + dy * dy);
                                     },
                                     [&](const ShapePolygon& shapePolygon) {
                                         const auto& points = shapePolygon.polygonPoints;
                                         bool inside = false;
                                         auto nearest = std::numeric_limits<std::int64_t>::max();
                                         for (std::size_t index = 0; index < points.size(); ++index) {
                                             const auto& a = points.at(index);
                                             const auto& b = points.at((index + 1) % points.size());
                                             const auto ax = sixteenths(a.x);
                                             const auto ay = sixteenths(a.y);
                                             const auto bx = sixteenths(b.x);
                                             const auto by = sixteenths(b.y);
                                             // Even-odd: the edge crosses the horizontal line through the point on its east.
                                             if ((ay > y) != (by > y)) {
                                                 const auto side = (bx - ax) * (y - ay) - (x - ax) * (by - ay);
                                                 if ((by > ay) == (side > 0)) {
                                                     inside = !inside;
                                                 }
                                             }
                                             nearest = std::min(nearest, this->segmentDistance(x, y, ax, ay, bx, by));
                                         }
                                         if (inside) {
                                             return std::int64_t(0);
                                         }
                                         return nearest;
                                     },
                                     [&](const ShapePath& shapePath) {
                                         const auto& points = shapePath.polygonPoints;
                                         auto nearest = std::numeric_limits<std::int64_t>::max();
                                         for (std::size_t index = 0; index + 1 < points.size(); ++index) {
                                             const auto& a = points.at(index);
                                             const auto& b = points.at(index + 1);
                                             nearest = std::min(nearest,
                                                                this->segmentDistance(x,
                                                                                      y,
                                                                                      sixteenths(a.x),
                                                                                      sixteenths(a.y),
                                                                                      sixteenths(b.x),
                                                                                      sixteenths(b.y)));
                                         }
                                         return std::max<std::int64_t>(nearest - sixteenths(shapePath.width) / 2, 0);
                                     }},
                          terrainShape);
    }

    void ShapeDistance::bounds(const TerrainShape& terrainShape,
                               std::int64_t& x0,
                               std::int64_t& y0,
                               std::int64_t& x1,
                               std::int64_t& y1) const {
        std::visit(Overloaded{[&](const ShapeDisc& shapeDisc) {
                                  const auto radius = sixteenths(shapeDisc.radius);
                                  x0 = sixteenths(shapeDisc.x) - radius;
                                  y0 = sixteenths(shapeDisc.y) - radius;
                                  x1 = sixteenths(shapeDisc.x) + radius;
                                  y1 = sixteenths(shapeDisc.y) + radius;
                              },
                              [&](const ShapeRectangle& shapeRectangle) {
                                  x0 = sixteenths(shapeRectangle.x0);
                                  y0 = sixteenths(shapeRectangle.y0);
                                  x1 = sixteenths(shapeRectangle.x1);
                                  y1 = sixteenths(shapeRectangle.y1);
                              },
                              [&](const ShapePolygon& shapePolygon) {
                                  x0 = y0 = std::numeric_limits<std::int64_t>::max();
                                  x1 = y1 = std::numeric_limits<std::int64_t>::min();
                                  for (const auto& point: shapePolygon.polygonPoints) {
                                      x0 = std::min(x0, sixteenths(point.x));
                                      y0 = std::min(y0, sixteenths(point.y));
                                      x1 = std::max(x1, sixteenths(point.x));
                                      y1 = std::max(y1, sixteenths(point.y));
                                  }
                              },
                              [&](const ShapePath& shapePath) {
                                  x0 = y0 = std::numeric_limits<std::int64_t>::max();
                                  x1 = y1 = std::numeric_limits<std::int64_t>::min();
                                  for (const auto& point: shapePath.polygonPoints) {
                                      x0 = std::min(x0, sixteenths(point.x));
                                      y0 = std::min(y0, sixteenths(point.y));
                                      x1 = std::max(x1, sixteenths(point.x));
                                      y1 = std::max(y1, sixteenths(point.y));
                                  }
                                  const auto half = sixteenths(shapePath.width) / 2;
                                  x0 -= half;
                                  y0 -= half;
                                  x1 += half;
                                  y1 += half;
                              }},
                   terrainShape);
    }
}
