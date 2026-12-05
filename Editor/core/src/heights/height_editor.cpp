#include "heights/height_editor.h"

#include "heights/brush_falloff.h"
#include "heights/height_brush.h"
#include "heights/height_shaper.h"
#include "heights/terrain_ramp.h"
#include "map_file.h"
#include "overloaded.h"
#include "terrain/cliff_rule.h"
#include "terrain/integer_math.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace end_editor {

    namespace {
        // MoundTool's MIN_DELAY_TIME: 60 ms between two applications while the mouse is held.
        constexpr std::int64_t moundDelay = 60;

        std::string worldUnits(double value) {
            std::array<char, 32> text{};
            std::snprintf(text.data(), text.size(), "%g", value);
            return text.data();
        }

        std::string signedWorldUnits(double value) {
            return (value > 0 ? "+" : "") + worldUnits(value);
        }

        TerrainRectangle unite(const std::optional<TerrainRectangle>& left, const TerrainRectangle& right) {
            if (!left) {
                return right;
            }
            return TerrainRectangle{std::min(left->x0, right.x0),
                                    std::min(left->y0, right.y0),
                                    std::max(left->x1, right.x1),
                                    std::max(left->y1, right.y1)};
        }

        const char* heightToolName(HeightTool heightTool) {
            switch (heightTool) {
                case HeightTool::raise:
                    return "Raise";
                case HeightTool::lower:
                    return "Lower";
                case HeightTool::plateau:
                    return "Plateau";
                case HeightTool::smooth:
                    return "Smooth";
                case HeightTool::ramp:
                    return "Ramp";
            }
            return "";
        }
    }

    std::int32_t HeightEditor::brushSamples(float worldUnits, std::int32_t lowest, std::int32_t highest) const {
        return std::clamp(std::int32_t(std::floor(double(worldUnits) / mapXYFactor + 0.5)), lowest, highest);
    }

    std::int32_t HeightEditor::heightSteps(float worldUnits, std::int32_t lowest, std::int32_t highest) const {
        return std::clamp(std::int32_t(floorDivide(sixteenths(worldUnits) + 5, 10)), lowest, highest);
    }

    std::string HeightEditor::describe(std::string_view what,
                                       const MapTerrain& terrain,
                                       const std::vector<std::uint8_t>& heightsBefore,
                                       const std::vector<std::uint8_t>& passabilityBefore,
                                       const TerrainRectangle& terrainRectangle) const {
        const auto x0 = std::max(terrainRectangle.x0, 0);
        const auto y0 = std::max(terrainRectangle.y0, 0);
        const auto x1 = std::min(terrainRectangle.x1, terrain.width);
        const auto y1 = std::min(terrainRectangle.y1, terrain.height);
        std::int64_t changed = 0;
        int lowest = 0;
        int highest = 0;
        std::int64_t impassable = 0;
        std::int64_t passable = 0;
        MapTerrain before;
        before.width = terrain.width;
        before.height = terrain.height;
        before.cellCliffState = passabilityBefore;
        const CliffRule cliffRule;
        for (auto y = y0; y < y1; ++y) {
            for (auto x = x0; x < x1; ++x) {
                const auto index = std::size_t(y) * std::size_t(terrain.width) + std::size_t(x);
                const auto difference = int(terrain.heights.at(index)) - int(heightsBefore.at(index));
                if (difference != 0) {
                    lowest = changed == 0 ? difference : std::min(lowest, difference);
                    highest = changed == 0 ? difference : std::max(highest, difference);
                    ++changed;
                }
                const bool was = cliffRule.cliffState(before, x, y);
                const bool now = cliffRule.cliffState(terrain, x, y);
                impassable += !was && now;
                passable += was && !now;
            }
        }
        std::string note(what);
        if (changed == 0) {
            note += ": the ground did not change";
        } else {
            note += ": " + std::to_string(changed) + (changed == 1 ? " sample" : " samples") + " changed (";
            if (lowest == highest) {
                note += signedWorldUnits(lowest * double(mapHeightScale));
            } else {
                note += signedWorldUnits(lowest * double(mapHeightScale)) + " to " +
                        signedWorldUnits(highest * double(mapHeightScale));
            }
            note += " world units)";
        }
        if (impassable > 0 || passable > 0) {
            note += "; passability by the engine's rule: " + std::to_string(impassable) +
                    (impassable == 1 ? " cell" : " cells") + " became impassable (cliff), " + std::to_string(passable) +
                    " passable";
        }
        return note;
    }

    bool HeightEditor::configure(const HeightEdit& heightEdit, HeightToolState& heightToolState) const {
        return std::visit(Overloaded{[&](const UseHeightTool&) {
                                         return true;
                                     },
                                     [&](const SetHeightBrush& setHeightBrush) {
                                         heightToolState.brushShape = setHeightBrush.brushShape;
                                         heightToolState.width = this->brushSamples(setHeightBrush.width, 1, 51);
                                         heightToolState.feather = this->brushSamples(setHeightBrush.feather, 0, 20);
                                         return true;
                                     },
                                     [&](const SetHeightStrength& setHeightStrength) {
                                         heightToolState.strength =
                                             this->heightSteps(setHeightStrength.strength, 1, 21);
                                         return true;
                                     },
                                     [&](const SetHeightTarget& setHeightTarget) {
                                         heightToolState.target = this->heightSteps(setHeightTarget.height, 0, 255);
                                         return true;
                                     },
                                     [&](const SetSmoothing& setSmoothing) {
                                         heightToolState.smoothRate = setSmoothing.rate;
                                         heightToolState.smoothRadius = setSmoothing.radius;
                                         return true;
                                     },
                                     [&](const SetRampWidth& setRampWidth) {
                                         heightToolState.rampWidth = setRampWidth.width;
                                         return true;
                                     },
                                     [&](const auto&) {
                                         return false;
                                     }},
                          heightEdit);
    }

    HeightOutcome
    HeightEditor::run(const HeightEdit& heightEdit, MapDocument& document, HeightToolState& heightToolState) const {
        const HeightShaper heightShaper;
        return std::visit(
            Overloaded{[&](const ShapeHeight& shapeHeight) {
                           const auto& terrain = document.terrain();
                           const auto terrainRectangle =
                               heightShaper.reach(terrain, shapeHeight.terrainShape, shapeHeight.feather);
                           if (!terrainRectangle || terrain.heights.empty()) {
                               return HeightOutcome{false, "The shape is outside the map", true};
                           }
                           const auto steps = this->heightSteps(shapeHeight.value, 0, 255);
                           const auto heightsBefore = terrain.heights;
                           const auto passabilityBefore = terrain.cellCliffState;
                           document.changeTerrain(*terrainRectangle, [&](MapTerrain& changedTerrain) {
                               heightShaper.height(changedTerrain,
                                                   shapeHeight.terrainShape,
                                                   shapeHeight.heightMode,
                                                   steps,
                                                   shapeHeight.feather);
                           });
                           return HeightOutcome{true,
                                                this->describe("Height",
                                                               document.terrain(),
                                                               heightsBefore,
                                                               passabilityBefore,
                                                               *terrainRectangle),
                                                false};
                       },
                       [&](const ShapeSmooth& shapeSmooth) {
                           const auto& terrain = document.terrain();
                           const auto terrainRectangle = heightShaper.reach(terrain, shapeSmooth.terrainShape, 0);
                           if (!terrainRectangle || terrain.heights.empty()) {
                               return HeightOutcome{false, "The shape is outside the map", true};
                           }
                           const auto rate = std::int32_t(std::floor(double(shapeSmooth.strength) * 255 + 0.5));
                           const auto heightsBefore = terrain.heights;
                           const auto passabilityBefore = terrain.cellCliffState;
                           document.changeTerrain(*terrainRectangle, [&](MapTerrain& changedTerrain) {
                               heightShaper.smooth(changedTerrain, shapeSmooth.terrainShape, rate, shapeSmooth.radius);
                           });
                           return HeightOutcome{true,
                                                this->describe("Smooth",
                                                               document.terrain(),
                                                               heightsBefore,
                                                               passabilityBefore,
                                                               *terrainRectangle),
                                                false};
                       },
                       [&](const RampTerrain& rampTerrain) {
                           return this->rampBetween(document, rampTerrain);
                       },
                       [&](const auto& setting) {
                           // The tool and its settings: configure().
                           return HeightOutcome{this->configure(HeightEdit{setting}, heightToolState), "", false};
                       },
                       [&](const GridHeights& gridHeights) {
                           const auto& terrain = document.terrain();
                           const auto terrainRectangle = heightShaper.gridReach(terrain,
                                                                                gridHeights.x0,
                                                                                gridHeights.y0,
                                                                                gridHeights.spacing,
                                                                                gridHeights.columns,
                                                                                gridHeights.rows);
                           if (!terrainRectangle || terrain.heights.empty()) {
                               return HeightOutcome{false, "The grid is outside the map", true};
                           }
                           const auto heightsBefore = terrain.heights;
                           const auto passabilityBefore = terrain.cellCliffState;
                           document.changeTerrain(*terrainRectangle, [&](MapTerrain& changedTerrain) {
                               heightShaper.grid(changedTerrain,
                                                 gridHeights.x0,
                                                 gridHeights.y0,
                                                 gridHeights.spacing,
                                                 gridHeights.columns,
                                                 gridHeights.rows,
                                                 gridHeights.values);
                           });
                           return HeightOutcome{true,
                                                this->describe("Heights",
                                                               document.terrain(),
                                                               heightsBefore,
                                                               passabilityBefore,
                                                               *terrainRectangle),
                                                false};
                       }},
            heightEdit);
    }

    void
    HeightEditor::beginStroke(const MapDocument& document, HeightTool heightTool, HeightStroke& heightStroke) const {
        HeightBrush().begin(document.terrain(), heightTool, heightStroke);
    }

    bool HeightEditor::applyBrush(MapDocument& document,
                                  const HeightToolState& heightToolState,
                                  HeightStroke& heightStroke,
                                  const PolygonPoint& polygonPoint,
                                  std::optional<std::int64_t> now) const {
        const auto& terrain = document.terrain();
        if (terrain.heights.empty()) {
            return false;
        }
        const auto heightTool = heightStroke.heightTool;
        if ((heightTool == HeightTool::raise || heightTool == HeightTool::lower) && now && heightStroke.lastTime &&
            *now - *heightStroke.lastTime < moundDelay) {
            return false;
        }
        std::int32_t centerX = 0;
        std::int32_t centerY = 0;
        BrushFalloff().centerIndex(terrain, polygonPoint, heightToolState.width, centerX, centerY);
        if (heightTool == HeightTool::plateau && heightStroke.lastCenterX == centerX &&
            heightStroke.lastCenterY == centerY) {
            return false;
        }
        if (now) {
            heightStroke.lastTime = now;
        }
        const HeightBrush heightBrush;
        const auto terrainRectangle = heightBrush.reach(heightToolState, heightTool, centerX, centerY);
        document.changeTerrain(terrainRectangle, [&](MapTerrain& changedTerrain) {
            heightBrush.apply(changedTerrain, heightToolState, heightStroke, centerX, centerY);
        });
        heightStroke.changedTerrainRectangle = unite(heightStroke.changedTerrainRectangle, terrainRectangle);
        return true;
    }

    HeightOutcome HeightEditor::endStroke(const MapDocument& document, const HeightStroke& heightStroke) const {
        if (!heightStroke.changedTerrainRectangle) {
            return HeightOutcome{false, "", false};
        }
        // The heights at the press: the smooth stroke may have started again from later ones.
        return HeightOutcome{
            true,
            this->describe(heightToolName(heightStroke.heightTool),
                           document.terrain(),
                           heightStroke.heightTool == HeightTool::smooth ? heightStroke.pressed : heightStroke.original,
                           heightStroke.passability,
                           *heightStroke.changedTerrainRectangle),
            false};
    }

    HeightOutcome HeightEditor::ramp(MapDocument& document,
                                     const HeightToolState& heightToolState,
                                     const PolygonPoint& startPolygonPoint,
                                     const PolygonPoint& endPolygonPoint) const {
        if (startPolygonPoint.x == endPolygonPoint.x && startPolygonPoint.y == endPolygonPoint.y) {
            return HeightOutcome{false,
                                 "Drag from one end of the ramp to the other: the ends are at the same point",
                                 true};
        }
        return this->rampBetween(document,
                                 RampTerrain{RampEnd{startPolygonPoint.x, startPolygonPoint.y, std::nullopt},
                                             RampEnd{endPolygonPoint.x, endPolygonPoint.y, std::nullopt},
                                             heightToolState.rampWidth});
    }

    HeightOutcome HeightEditor::rampBetween(MapDocument& document, const RampTerrain& rampTerrain) const {
        const TerrainRamp terrainRamp;
        const auto& terrain = document.terrain();
        const auto terrainRectangle =
            terrainRamp.reach(terrain, rampTerrain.startRampEnd, rampTerrain.endRampEnd, rampTerrain.width);
        if (!terrainRectangle || terrain.heights.empty()) {
            return HeightOutcome{false, "The ramp is outside the map", true};
        }
        const auto heightsBefore = terrain.heights;
        const auto passabilityBefore = terrain.cellCliffState;
        document.changeTerrain(*terrainRectangle, [&](MapTerrain& changedTerrain) {
            terrainRamp.apply(changedTerrain, rampTerrain.startRampEnd, rampTerrain.endRampEnd, rampTerrain.width);
        });
        return HeightOutcome{
            true,
            this->describe("Ramp", document.terrain(), heightsBefore, passabilityBefore, *terrainRectangle),
            false};
    }
}
