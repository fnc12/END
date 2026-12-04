#include "water/water_editor.h"

#include "overloaded.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace end_editor {

    namespace {
        // WorldBuilder's default spacing of a fill's points (WaterOptions::OnInitDialog: 2 cells).
        constexpr float defaultSpacing = 2 * mapXYFactor;

        PolygonTriggerOutcome refused(std::string note) {
            return PolygonTriggerOutcome{false, std::move(note), true};
        }

        PolygonTriggerOutcome done(std::string note) {
            return PolygonTriggerOutcome{true, std::move(note), false};
        }

        std::string quoted(std::string_view name) {
            return "'" + std::string(name) + "'";
        }

        std::string units(float value) {
            auto text = std::to_string(std::round(value * 1000) / 1000);
            text.erase(text.find_last_not_of('0') + 1);
            if (!text.empty() && text.back() == '.') {
                text.pop_back();
            }
            return text;
        }

        std::int32_t wholeUnits(float value) {
            return std::int32_t(std::floor(value + 0.5f));
        }

        std::string describe(const MapPolygon& polygon) {
            return quoted(polygon.name) + " (id " + std::to_string(polygon.id) + ", " +
                   std::to_string(polygon.points.size()) + " points)";
        }
    }

    std::int32_t WaterEditor::wholeHeight(float height) const {
        return wholeUnits(height);
    }

    const MapPolygon* WaterEditor::named(const MapDocument& mapDocument, std::string_view name) const {
        const auto& polygons = mapDocument.map().polygons;
        const auto found = std::find_if(polygons.begin(), polygons.end(), [&](const MapPolygon& polygon) {
            return polygon.name == name;
        });
        return found == polygons.end() ? nullptr : &*found;
    }

    PolygonTriggerOutcome WaterEditor::run(const WaterEdit& waterEdit,
                                           MapDocument& mapDocument,
                                           PolygonTriggerState& polygonTriggerState) const {
        return std::visit(Overloaded{[](const UseWaterTool&) {
                                         return PolygonTriggerOutcome{};
                                     },
                                     [](const ChooseWaterToolMode&) {
                                         return PolygonTriggerOutcome{};
                                     },
                                     [](const SetWaterToolHeight&) {
                                         return PolygonTriggerOutcome{};
                                     },
                                     [&](const auto& command) {
                                         return this->apply(command, mapDocument, polygonTriggerState);
                                     }},
                          waterEdit);
    }

    PolygonTriggerOutcome WaterEditor::place(MapDocument& mapDocument,
                                             PolygonTriggerState& polygonTriggerState,
                                             std::string name,
                                             std::vector<std::array<std::int32_t, 3>> points,
                                             std::string_view how) const {
        if (points.size() < 3) {
            return refused("A water area needs three points or more: with fewer it has no inside, so nothing is "
                           "ever in its water");
        }
        if (name.empty()) {
            // WorldBuilder's name of a new water area.
            auto number = mapDocument.nextPolygon();
            name = "Water Area " + std::to_string(number);
            while (this->polygonTriggerEditor.nameTaken(mapDocument, name, std::numeric_limits<std::int32_t>::min())) {
                name = "Water Area " + std::to_string(++number);
            }
        }
        const auto height = points.front().at(2);
        if (const auto* found = this->named(mapDocument, name)) {
            if (!found->water) {
                return refused("The polygon trigger " + quoted(name) +
                               " is an area, not a water area (it has no water flag): choose another name, the game "
                               "finds a polygon trigger by its name");
            }
            if (found->river) {
                return refused(quoted(name) + " is a river: its banks have heights of their own, and rivers are kept "
                                              "as they are (the editor does not edit rivers yet)");
            }
            auto polygon = *found;
            polygon.points = std::move(points);
            const auto description = describe(polygon);
            if (!mapDocument.setPolygon(polygon.id, std::move(polygon))) {
                return PolygonTriggerOutcome{false, "Water area " + quoted(name) + " is like that already", false};
            }
            polygonTriggerState.selected = found->id;
            polygonTriggerState.point = -1;
            return done(std::string(how) + " water area " + description + " at height " + std::to_string(height));
        }
        if (this->polygonTriggerEditor.nameTaken(mapDocument, name, std::numeric_limits<std::int32_t>::min())) {
            return refused("The name " + quoted(name) +
                           " is in use: a waypoint has it (the game finds a polygon trigger by its name)");
        }
        MapPolygon polygon;
        polygon.name = std::move(name);
        polygon.water = true;
        polygon.points = std::move(points);
        const auto id = mapDocument.addPolygon(std::move(polygon));
        polygonTriggerState.selected = id;
        polygonTriggerState.point = -1;
        return done("Made water area " + describe(*mapDocument.findPolygon(id)) + " at height " +
                    std::to_string(height));
    }

    PolygonTriggerOutcome WaterEditor::apply(const SetWaterArea& setWaterArea,
                                             MapDocument& mapDocument,
                                             PolygonTriggerState& polygonTriggerState) const {
        const auto height = this->wholeHeight(setWaterArea.height);
        std::vector<std::array<std::int32_t, 3>> points;
        points.reserve(setWaterArea.polygonPoints.size());
        for (const auto& polygonPoint: setWaterArea.polygonPoints) {
            points.push_back({wholeUnits(polygonPoint.x), wholeUnits(polygonPoint.y), height});
        }
        return this->place(mapDocument,
                           polygonTriggerState,
                           setWaterArea.name,
                           std::move(points),
                           "Set the outline of");
    }

    PolygonTriggerOutcome WaterEditor::fill(MapDocument& mapDocument,
                                            PolygonTriggerState& polygonTriggerState,
                                            std::string name,
                                            PolygonPoint at,
                                            std::int32_t height,
                                            float spacing) const {
        const auto& terrain = mapDocument.terrain();
        const auto lowest = -float(terrain.border) * mapXYFactor;
        const auto highestX = float(terrain.width - 1 - terrain.border) * mapXYFactor;
        const auto highestY = float(terrain.height - 1 - terrain.border) * mapXYFactor;
        if (!(at.x >= lowest && at.y >= lowest && at.x < highestX && at.y < highestY)) {
            return refused("The point " + units(at.x) + ", " + units(at.y) + " is outside the map");
        }
        if (!this->waterTracer.wetAt(terrain, at, height)) {
            return refused("The ground at " + units(at.x) + ", " + units(at.y) + " is above the water height " +
                           std::to_string(height) +
                           ": a water fill starts where the ground is under the water, and traces where the water "
                           "meets it");
        }
        auto points = this->waterTracer.fill(terrain, at, height, spacing);
        if (points.size() < 3) {
            return refused("The trace found no water area there (fewer than three points)");
        }
        return this->place(mapDocument,
                           polygonTriggerState,
                           std::move(name),
                           std::move(points),
                           "Traced the outline of");
    }

    PolygonTriggerOutcome WaterEditor::fillAt(MapDocument& mapDocument,
                                              PolygonTriggerState& polygonTriggerState,
                                              const WaterToolState& waterToolState,
                                              PolygonPoint at) const {
        return this->fill(mapDocument, polygonTriggerState, "", at, waterToolState.height, defaultSpacing);
    }

    PolygonTriggerOutcome WaterEditor::apply(const FillWaterArea& fillWaterArea,
                                             MapDocument& mapDocument,
                                             PolygonTriggerState& polygonTriggerState) const {
        return this->fill(mapDocument,
                          polygonTriggerState,
                          fillWaterArea.name,
                          fillWaterArea.polygonPoint,
                          this->wholeHeight(fillWaterArea.height),
                          fillWaterArea.spacing);
    }

    PolygonTriggerOutcome WaterEditor::apply(const SetWaterHeight& setWaterHeight,
                                             MapDocument& mapDocument,
                                             PolygonTriggerState& polygonTriggerState) const {
        const auto* found = this->named(mapDocument, setWaterHeight.name);
        if (!found || !found->water) {
            return refused("This map has no water area " + quoted(setWaterHeight.name));
        }
        if (found->river) {
            return refused(quoted(setWaterHeight.name) +
                           " is a river: its banks have heights of their own, and rivers are kept as they are (the "
                           "editor does not edit rivers yet)");
        }
        const auto height = this->wholeHeight(setWaterHeight.height);
        auto polygon = *found;
        for (auto& point: polygon.points) {
            point.at(2) = height;
        }
        const auto id = polygon.id;
        if (!mapDocument.setPolygon(id, std::move(polygon))) {
            return PolygonTriggerOutcome{false,
                                         "Water area " + quoted(setWaterHeight.name) + " is at height " +
                                             std::to_string(height) + " already",
                                         false};
        }
        polygonTriggerState.selected = id;
        polygonTriggerState.point = -1;
        return done("Water area " + quoted(setWaterHeight.name) + " is at height " + std::to_string(height) + " now");
    }
}
