#include "passability/passability_editor.h"

#include "heights/brush_falloff.h"
#include "map_file.h"
#include "overloaded.h"
#include "terrain/cliff_rule.h"
#include "terrain/shape_distance.h"
#include "textures/paint_brush.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace end_editor {

    namespace {
        // The brush is applied every half cell between two mouse positions (WorldBuilder's TileTool steps
        // every 2 pixels of the view between them), as Paint's.
        constexpr double strokeStep = mapXYFactor / 2;

        // What the mode gives the cell: its bit (impassable = set).
        bool bitFor(const MapTerrain& terrain, PassabilityMode passabilityMode, std::int32_t x, std::int32_t y) {
            switch (passabilityMode) {
                case PassabilityMode::passable:
                    return false;
                case PassabilityMode::impassable:
                    return true;
                case PassabilityMode::fromHeights:
                    return CliffRule().isCliffFromHeights(terrain, x, y);
            }
            return false;
        }
    }

    bool PassabilityEditor::configure(const PassabilityEdit& passabilityEdit,
                                      PassabilityToolState& passabilityToolState) const {
        if (const auto* setPassabilityMode = std::get_if<SetPassabilityMode>(&passabilityEdit)) {
            passabilityToolState.passabilityMode = setPassabilityMode->passabilityMode;
            return true;
        }
        if (const auto* showPassability = std::get_if<ShowPassability>(&passabilityEdit)) {
            passabilityToolState.shown = showPassability->shown;
            return true;
        }
        return std::holds_alternative<UsePassabilityTool>(passabilityEdit);
    }

    PassabilityOutcome PassabilityEditor::run(const PassabilityEdit& passabilityEdit,
                                              MapDocument& document,
                                              PassabilityToolState& passabilityToolState) const {
        return std::visit(
            Overloaded{[&](const PaintPassability& paintPassability) {
                           return this->paint(document, paintPassability);
                       },
                       [&](const auto&) {
                           return PassabilityOutcome{this->configure(passabilityEdit, passabilityToolState), "", false};
                       }},
            passabilityEdit);
    }

    std::string
    PassabilityEditor::describe(std::string_view what, std::int64_t madeImpassable, std::int64_t madePassable) const {
        return std::string(what) + ": " + std::to_string(madeImpassable) + (madeImpassable == 1 ? " cell" : " cells") +
               " became impassable (cliff), " + std::to_string(madePassable) + " passable";
    }

    PassabilityOutcome PassabilityEditor::paint(MapDocument& document, const PaintPassability& paintPassability) const {
        const auto& terrain = document.terrain();
        if (terrain.cellCliffState.empty()) {
            return PassabilityOutcome{false, "The map has no passability bits (no BlendTileData)", true};
        }
        // The cells whose middle is in the shape, row by row from the south (terrain.paint's cells).
        const ShapeDistance shapeDistance;
        std::int64_t boundX0 = 0;
        std::int64_t boundY0 = 0;
        std::int64_t boundX1 = 0;
        std::int64_t boundY1 = 0;
        shapeDistance.bounds(paintPassability.terrainShape, boundX0, boundY0, boundX1, boundY1);
        const auto cellUnits = std::int64_t(mapXYFactor * 16);
        const auto firstX = std::max<std::int64_t>(boundX0 / cellUnits - 1 + terrain.border, 0);
        const auto firstY = std::max<std::int64_t>(boundY0 / cellUnits - 1 + terrain.border, 0);
        const auto lastX = std::min<std::int64_t>(boundX1 / cellUnits + 1 + terrain.border, terrain.width - 2);
        const auto lastY = std::min<std::int64_t>(boundY1 / cellUnits + 1 + terrain.border, terrain.height - 2);
        const CliffRule cliffRule;
        std::vector<std::array<std::int32_t, 2>> changedCells;
        bool inShape = false;
        std::int64_t madeImpassable = 0;
        std::int64_t madePassable = 0;
        for (auto y = firstY; y <= lastY; ++y) {
            for (auto x = firstX; x <= lastX; ++x) {
                const auto middleX = (x - terrain.border) * cellUnits + cellUnits / 2;
                const auto middleY = (y - terrain.border) * cellUnits + cellUnits / 2;
                if (shapeDistance.distance(paintPassability.terrainShape, middleX, middleY) != 0) {
                    continue;
                }
                inShape = true;
                const auto cellX = std::int32_t(x);
                const auto cellY = std::int32_t(y);
                const bool bit = bitFor(terrain, paintPassability.passabilityMode, cellX, cellY);
                if (bit == cliffRule.cliffState(terrain, cellX, cellY)) {
                    continue;
                }
                changedCells.push_back({cellX, cellY});
                if (bit) {
                    ++madeImpassable;
                } else {
                    ++madePassable;
                }
            }
        }
        if (!inShape) {
            return PassabilityOutcome{false, "The shape holds the middle of no cell of the map: nothing changed", true};
        }
        const std::string what =
            paintPassability.passabilityMode == PassabilityMode::fromHeights ? "Passability by the engine's rule"
            : paintPassability.passabilityMode == PassabilityMode::passable  ? "Passability: passable"
                                                                             : "Passability: impassable";
        if (changedCells.empty()) {
            return PassabilityOutcome{false, this->describe(what, 0, 0) + " (every cell was so already)", false};
        }
        std::int32_t x0 = terrain.width;
        std::int32_t y0 = terrain.height;
        std::int32_t x1 = 0;
        std::int32_t y1 = 0;
        for (const auto& [x, y]: changedCells) {
            x0 = std::min(x0, x);
            y0 = std::min(y0, y);
            x1 = std::max(x1, x + 1);
            y1 = std::max(y1, y + 1);
        }
        document.begin();
        document.changeTerrain(TerrainRectangle{x0, y0, x1, y1}, [&](MapTerrain& changedTerrain) {
            for (const auto& [x, y]: changedCells) {
                cliffRule.setCliffState(changedTerrain, x, y, !cliffRule.cliffState(changedTerrain, x, y));
            }
        });
        document.commit();
        return PassabilityOutcome{true, this->describe(what, madeImpassable, madePassable), false};
    }

    void PassabilityEditor::beginStroke(const PassabilityToolState& passabilityToolState,
                                        PassabilityStroke& passabilityStroke) const {
        passabilityStroke = PassabilityStroke{};
        passabilityStroke.passabilityMode = passabilityToolState.passabilityMode;
    }

    bool PassabilityEditor::applyBrush(MapDocument& document,
                                       const HeightToolState& heightToolState,
                                       PassabilityStroke& passabilityStroke,
                                       const PolygonPoint& polygonPoint) const {
        const auto& terrain = document.terrain();
        if (terrain.cellCliffState.empty() || !std::isfinite(polygonPoint.x) || !std::isfinite(polygonPoint.y)) {
            return false;
        }
        const auto from = passabilityStroke.lastPoint.value_or(polygonPoint);
        const auto dx = double(polygonPoint.x) - double(from.x);
        const auto dy = double(polygonPoint.y) - double(from.y);
        const auto steps = std::max(1, int(std::ceil(std::hypot(dx, dy) / strokeStep)));
        const auto width = heightToolState.width;
        const BrushFalloff brushFalloff;
        const PaintBrush paintBrush;
        const CliffRule cliffRule;
        bool changed = false;
        for (int step = 1; step <= steps; ++step) {
            const PolygonPoint at{float(double(from.x) + dx * step / steps), float(double(from.y) + dy * step / steps)};
            std::int32_t centerX = 0;
            std::int32_t centerY = 0;
            brushFalloff.centerIndex(terrain, at, width, centerX, centerY);
            if (passabilityStroke.lastCenterX == centerX && passabilityStroke.lastCenterY == centerY) {
                continue;
            }
            passabilityStroke.lastCenterX = centerX;
            passabilityStroke.lastCenterY = centerY;
            // The cells whose bit would change (only those go into the step and the view).
            std::vector<std::array<std::int32_t, 2>> changedCells;
            paintBrush.forEachCell(terrain,
                                   heightToolState.brushShape,
                                   width,
                                   centerX,
                                   centerY,
                                   [&](std::int32_t x, std::int32_t y) {
                                       const bool bit = bitFor(terrain, passabilityStroke.passabilityMode, x, y);
                                       if (bit != cliffRule.cliffState(terrain, x, y)) {
                                           changedCells.push_back({x, y});
                                       }
                                   });
            if (changedCells.empty()) {
                continue;
            }
            const auto minX = centerX - width / 2;
            const auto minY = centerY - width / 2;
            document.changeTerrain(TerrainRectangle{minX, minY, minX + width, minY + width},
                                   [&](MapTerrain& changedTerrain) {
                                       for (const auto& [x, y]: changedCells) {
                                           const bool bit = !cliffRule.cliffState(changedTerrain, x, y);
                                           cliffRule.setCliffState(changedTerrain, x, y, bit);
                                           if (bit) {
                                               ++passabilityStroke.madeImpassable;
                                           } else {
                                               ++passabilityStroke.madePassable;
                                           }
                                       }
                                   });
            changed = true;
        }
        passabilityStroke.lastPoint = polygonPoint;
        return changed;
    }

    PassabilityOutcome PassabilityEditor::endStroke(const PassabilityStroke& passabilityStroke) const {
        const bool done = passabilityStroke.madeImpassable != 0 || passabilityStroke.madePassable != 0;
        const std::string what = passabilityStroke.passabilityMode == PassabilityMode::passable
                                     ? "Passability brush: passable"
                                     : "Passability brush: impassable";
        return PassabilityOutcome{
            done,
            this->describe(what, passabilityStroke.madeImpassable, passabilityStroke.madePassable),
            false};
    }
}
