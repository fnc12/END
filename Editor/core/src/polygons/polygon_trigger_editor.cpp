#include "polygons/polygon_trigger_editor.h"

#include "overloaded.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace end_editor {

    namespace {
        // WorldBuilder's PolygonTool: floor(x + 0.5).
        std::int32_t wholeUnits(float value) {
            return std::int32_t(std::floor(value + 0.5f));
        }

        PolygonTriggerOutcome refused(std::string note) {
            return PolygonTriggerOutcome{false, std::move(note), true};
        }

        PolygonTriggerOutcome done(std::string note) {
            return PolygonTriggerOutcome{true, std::move(note), false};
        }

        PolygonTriggerOutcome noSuchPolygon(std::int32_t id) {
            return refused("This map has no polygon trigger " + std::to_string(id));
        }

        PolygonTriggerOutcome tooFewPoints() {
            return refused("A polygon trigger needs three points or more: with fewer it has no inside, so nothing is "
                           "ever in it");
        }

        std::string quoted(std::string_view name) {
            return "'" + std::string(name) + "'";
        }

        // PolygonTrigger::pointInTrigger: a ray to +x crosses the edges an odd number of times.
        bool inside(const MapPolygon& polygon, PolygonPoint at) {
            const auto& points = polygon.points;
            bool in = false;
            for (std::size_t i = 0; i < points.size(); ++i) {
                const auto& first = points.at(i);
                const auto& second = points.at((i + 1) % points.size());
                if (first[1] == second[1]) {
                    continue;
                }
                if (float(first[1]) < at.y && float(second[1]) < at.y) {
                    continue;
                }
                if (float(first[1]) >= at.y && float(second[1]) >= at.y) {
                    continue;
                }
                if (float(first[0]) < at.x && float(second[0]) < at.x) {
                    continue;
                }
                const float crossing = float(first[0]) + float(second[0] - first[0]) * (at.y - float(first[1])) /
                                                             float(second[1] - first[1]);
                if (crossing >= at.x) {
                    in = !in;
                }
            }
            return in;
        }

        double area(const MapPolygon& polygon) {
            double twice = 0;
            const auto& points = polygon.points;
            for (std::size_t i = 0; i < points.size(); ++i) {
                const auto& first = points.at(i);
                const auto& second = points.at((i + 1) % points.size());
                twice += double(first[0]) * double(second[1]) - double(second[0]) * double(first[1]);
            }
            return std::abs(twice) / 2;
        }

        float distanceToSegment(PolygonPoint at,
                                const std::array<std::int32_t, 3>& from,
                                const std::array<std::int32_t, 3>& to) {
            const float x0 = float(from[0]);
            const float y0 = float(from[1]);
            const float dx = float(to[0]) - x0;
            const float dy = float(to[1]) - y0;
            const float length = dx * dx + dy * dy;
            float t = 0;
            if (length > 0) {
                t = std::clamp(((at.x - x0) * dx + (at.y - y0) * dy) / length, 0.0f, 1.0f);
            }
            return std::hypot(at.x - (x0 + t * dx), at.y - (y0 + t * dy));
        }
    }

    PolygonTriggerOutcome PolygonTriggerEditor::run(const PolygonTriggerEdit& polygonTriggerEdit,
                                                    MapDocument& mapDocument,
                                                    PolygonTriggerState& polygonTriggerState) const {
        return std::visit(Overloaded{[](const ShowPolygonTriggers&) {
                                         return PolygonTriggerOutcome{};
                                     },
                                     [](const UsePolygonTriggerTool&) {
                                         return PolygonTriggerOutcome{};
                                     },
                                     [&](const auto& command) {
                                         return this->apply(command, mapDocument, polygonTriggerState);
                                     }},
                          polygonTriggerEdit);
    }

    std::array<std::int32_t, 3> PolygonTriggerEditor::pointAt(const MapDocument& mapDocument,
                                                              const MapPolygon& polygon,
                                                              Point at,
                                                              std::optional<std::int32_t> waterHeight) const {
        std::int32_t z = wholeUnits(groundHeight(mapDocument.map(), at.x, at.y));
        if (polygon.water) {
            z = waterHeight.value_or(polygon.points.empty() ? z : polygon.points.front()[2]);
        }
        return {wholeUnits(at.x), wholeUnits(at.y), z};
    }

    bool PolygonTriggerEditor::nameTaken(const MapDocument& mapDocument, std::string_view name, std::int32_t id) const {
        const auto& polygons = mapDocument.map().polygons;
        const bool polygonHasIt = std::any_of(polygons.begin(), polygons.end(), [&](const MapPolygon& polygon) {
            return polygon.id != id && polygon.name == name;
        });
        if (polygonHasIt) {
            return true;
        }
        for (const auto& entry: mapDocument.objects()) {
            if (entry.id == 0 || entry.removed) {
                continue;
            }
            const auto* waypointName = findDictValue(entry.object.properties, "waypointName");
            if (waypointName && waypointName->text() == name) {
                return true;
            }
        }
        return false;
    }

    std::string PolygonTriggerEditor::defaultName(const MapDocument& mapDocument, bool water) const {
        const std::string prefix = water ? "Water Area " : "Area ";
        auto number = mapDocument.nextPolygon();
        auto name = prefix + std::to_string(number);
        while (this->nameTaken(mapDocument, name, std::numeric_limits<std::int32_t>::min())) {
            name = prefix + std::to_string(++number);
        }
        return name;
    }

    std::string PolygonTriggerEditor::describe(const MapPolygon& polygon) const {
        return "polygon trigger " + quoted(polygon.name) + " (id " + std::to_string(polygon.id) + ", " +
               std::to_string(polygon.points.size()) + " points)";
    }

    PolygonTriggerOutcome PolygonTriggerEditor::create(MapDocument& mapDocument,
                                                       PolygonTriggerState& polygonTriggerState,
                                                       std::string name,
                                                       const std::vector<Point>& points,
                                                       std::optional<std::int32_t> waterHeight) const {
        if (points.size() < 3) {
            return tooFewPoints();
        }
        if (name.empty()) {
            name = this->defaultName(mapDocument, waterHeight.has_value());
        } else if (this->nameTaken(mapDocument, name, std::numeric_limits<std::int32_t>::min())) {
            return refused("The name " + quoted(name) +
                           " is in use: another polygon trigger or a waypoint has it (the game finds an area by its "
                           "name and takes the first one)");
        }
        MapPolygon polygon;
        polygon.name = std::move(name);
        polygon.water = waterHeight.has_value();
        polygon.points.reserve(points.size());
        for (const auto& point: points) {
            polygon.points.push_back(this->pointAt(mapDocument, polygon, point, waterHeight));
        }
        const auto id = mapDocument.addPolygon(std::move(polygon));
        polygonTriggerState.selected = id;
        polygonTriggerState.point = -1;
        if (waterHeight) {
            return done("Created a water area, " + this->describe(*mapDocument.findPolygon(id)) + ", at height " +
                        std::to_string(*waterHeight));
        }
        return done("Created " + this->describe(*mapDocument.findPolygon(id)));
    }

    PolygonTriggerOutcome PolygonTriggerEditor::apply(const CreatePolygonTrigger& createPolygonTrigger,
                                                      MapDocument& mapDocument,
                                                      PolygonTriggerState& polygonTriggerState) const {
        return this->create(mapDocument,
                            polygonTriggerState,
                            createPolygonTrigger.name,
                            createPolygonTrigger.polygonPoints,
                            std::nullopt);
    }

    PolygonTriggerOutcome PolygonTriggerEditor::apply(const SetPolygonTriggerPoints& setPolygonTriggerPoints,
                                                      MapDocument& mapDocument,
                                                      PolygonTriggerState&) const {
        const auto* found = mapDocument.findPolygon(setPolygonTriggerPoints.id);
        if (!found) {
            return noSuchPolygon(setPolygonTriggerPoints.id);
        }
        if (setPolygonTriggerPoints.polygonPoints.size() < 3) {
            return tooFewPoints();
        }
        auto polygon = *found;
        polygon.points.clear();
        for (const auto& point: setPolygonTriggerPoints.polygonPoints) {
            polygon.points.push_back(this->pointAt(mapDocument, *found, point, std::nullopt));
        }
        const auto description = this->describe(polygon);
        if (!mapDocument.setPolygon(polygon.id, std::move(polygon))) {
            return PolygonTriggerOutcome{false, "The points are as they were", false};
        }
        return done("Set the points of " + description);
    }

    PolygonTriggerOutcome PolygonTriggerEditor::apply(const MovePolygonTriggerPoint& movePolygonTriggerPoint,
                                                      MapDocument& mapDocument,
                                                      PolygonTriggerState&) const {
        const auto* found = mapDocument.findPolygon(movePolygonTriggerPoint.id);
        if (!found) {
            return noSuchPolygon(movePolygonTriggerPoint.id);
        }
        if (movePolygonTriggerPoint.index >= int(found->points.size())) {
            return refused("Polygon trigger " + quoted(found->name) + " has no point " +
                           std::to_string(movePolygonTriggerPoint.index));
        }
        auto polygon = *found;
        auto& point = polygon.points.at(std::size_t(movePolygonTriggerPoint.index));
        point = this->pointAt(mapDocument, *found, movePolygonTriggerPoint.polygonPoint, point[2]);
        const auto description = this->describe(polygon);
        if (!mapDocument.setPolygon(polygon.id, std::move(polygon))) {
            return PolygonTriggerOutcome{false, "The point is there already", false};
        }
        return done("Moved point " + std::to_string(movePolygonTriggerPoint.index) + " of " + description);
    }

    PolygonTriggerOutcome PolygonTriggerEditor::apply(const InsertPolygonTriggerPoint& insertPolygonTriggerPoint,
                                                      MapDocument& mapDocument,
                                                      PolygonTriggerState& polygonTriggerState) const {
        const auto* found = mapDocument.findPolygon(insertPolygonTriggerPoint.id);
        if (!found) {
            return noSuchPolygon(insertPolygonTriggerPoint.id);
        }
        if (insertPolygonTriggerPoint.index > int(found->points.size())) {
            return refused("Polygon trigger " + quoted(found->name) + " has " + std::to_string(found->points.size()) +
                           " points: a new one goes at 0 to " + std::to_string(found->points.size()));
        }
        auto polygon = *found;
        polygon.points.insert(polygon.points.begin() + insertPolygonTriggerPoint.index,
                              this->pointAt(mapDocument, *found, insertPolygonTriggerPoint.polygonPoint, std::nullopt));
        const auto description = this->describe(polygon);
        mapDocument.setPolygon(polygon.id, std::move(polygon));
        if (polygonTriggerState.selected == insertPolygonTriggerPoint.id) {
            polygonTriggerState.point = insertPolygonTriggerPoint.index;
        }
        return done("Added point " + std::to_string(insertPolygonTriggerPoint.index) + " to " + description);
    }

    PolygonTriggerOutcome PolygonTriggerEditor::apply(const DeletePolygonTriggerPoint& deletePolygonTriggerPoint,
                                                      MapDocument& mapDocument,
                                                      PolygonTriggerState& polygonTriggerState) const {
        const auto* found = mapDocument.findPolygon(deletePolygonTriggerPoint.id);
        if (!found) {
            return noSuchPolygon(deletePolygonTriggerPoint.id);
        }
        if (deletePolygonTriggerPoint.index >= int(found->points.size())) {
            return refused("Polygon trigger " + quoted(found->name) + " has no point " +
                           std::to_string(deletePolygonTriggerPoint.index));
        }
        if (found->points.size() <= 3) {
            return tooFewPoints();
        }
        auto polygon = *found;
        polygon.points.erase(polygon.points.begin() + deletePolygonTriggerPoint.index);
        const auto description = this->describe(polygon);
        mapDocument.setPolygon(polygon.id, std::move(polygon));
        if (polygonTriggerState.selected == deletePolygonTriggerPoint.id) {
            polygonTriggerState.point = -1;
        }
        return done("Removed point " + std::to_string(deletePolygonTriggerPoint.index) + " of " + description);
    }

    PolygonTriggerOutcome PolygonTriggerEditor::apply(const MovePolygonTrigger& movePolygonTrigger,
                                                      MapDocument& mapDocument,
                                                      PolygonTriggerState&) const {
        const auto* found = mapDocument.findPolygon(movePolygonTrigger.id);
        if (!found) {
            return noSuchPolygon(movePolygonTrigger.id);
        }
        // MovePolygonUndoable: whole units, the heights stay.
        const auto dx = wholeUnits(movePolygonTrigger.offset.x);
        const auto dy = wholeUnits(movePolygonTrigger.offset.y);
        if (dx == 0 && dy == 0) {
            return PolygonTriggerOutcome{false, "Moved by nothing", false};
        }
        auto polygon = *found;
        for (auto& point: polygon.points) {
            point[0] += dx;
            point[1] += dy;
        }
        const auto description = this->describe(polygon);
        mapDocument.setPolygon(polygon.id, std::move(polygon));
        return done("Moved " + description);
    }

    PolygonTriggerOutcome PolygonTriggerEditor::apply(const RenamePolygonTrigger& renamePolygonTrigger,
                                                      MapDocument& mapDocument,
                                                      PolygonTriggerState&) const {
        const auto* found = mapDocument.findPolygon(renamePolygonTrigger.id);
        if (!found) {
            return noSuchPolygon(renamePolygonTrigger.id);
        }
        if (renamePolygonTrigger.name.empty()) {
            return refused("A polygon trigger needs a name: scripts and triggers find it by its name");
        }
        if (found->name == renamePolygonTrigger.name) {
            return PolygonTriggerOutcome{false, "The name is " + quoted(found->name) + " already", false};
        }
        if (this->nameTaken(mapDocument, renamePolygonTrigger.name, renamePolygonTrigger.id)) {
            return refused("The name " + quoted(renamePolygonTrigger.name) +
                           " is in use: another polygon trigger or a waypoint has it (the game finds an area by its "
                           "name and takes the first one)");
        }
        auto polygon = *found;
        const auto before = polygon.name;
        polygon.name = renamePolygonTrigger.name;
        mapDocument.setPolygon(polygon.id, std::move(polygon));
        return done("Renamed polygon trigger " + quoted(before) + " to " + quoted(renamePolygonTrigger.name));
    }

    PolygonTriggerOutcome PolygonTriggerEditor::apply(const DeletePolygonTrigger& deletePolygonTrigger,
                                                      MapDocument& mapDocument,
                                                      PolygonTriggerState& polygonTriggerState) const {
        const auto* found = mapDocument.findPolygon(deletePolygonTrigger.id);
        if (!found) {
            return noSuchPolygon(deletePolygonTrigger.id);
        }
        const auto description = this->describe(*found);
        mapDocument.removePolygon(deletePolygonTrigger.id);
        if (polygonTriggerState.selected == deletePolygonTrigger.id) {
            polygonTriggerState.selected.reset();
            polygonTriggerState.point = -1;
        }
        return done("Deleted " + description);
    }

    PolygonTriggerOutcome PolygonTriggerEditor::apply(const SelectPolygonTrigger& selectPolygonTrigger,
                                                      MapDocument& mapDocument,
                                                      PolygonTriggerState& polygonTriggerState) const {
        if (!selectPolygonTrigger.id) {
            polygonTriggerState.selected.reset();
            polygonTriggerState.point = -1;
            return PolygonTriggerOutcome{true, "", false};
        }
        const auto* found = mapDocument.findPolygon(*selectPolygonTrigger.id);
        if (!found) {
            return noSuchPolygon(*selectPolygonTrigger.id);
        }
        if (selectPolygonTrigger.point >= int(found->points.size())) {
            return refused("Polygon trigger " + quoted(found->name) + " has no point " +
                           std::to_string(selectPolygonTrigger.point));
        }
        polygonTriggerState.selected = found->id;
        polygonTriggerState.point = selectPolygonTrigger.point;
        return PolygonTriggerOutcome{true, "", false};
    }

    PolygonTriggerOutcome PolygonTriggerEditor::apply(const ClosePolygonTrigger&,
                                                      MapDocument& mapDocument,
                                                      PolygonTriggerState& polygonTriggerState) const {
        if (polygonTriggerState.draft.size() < 3) {
            return refused("Right-click three points or more first: a polygon trigger needs an inside");
        }
        const auto draft = std::move(polygonTriggerState.draft);
        polygonTriggerState.draft.clear();
        return this->create(mapDocument, polygonTriggerState, "", draft, polygonTriggerState.draftWater);
    }

    PolygonTriggerGrab PolygonTriggerEditor::grab(const MapDocument& mapDocument,
                                                  PolygonTriggerState& polygonTriggerState,
                                                  Point at,
                                                  float pickRadius) const {
        if (!polygonTriggerState.selected) {
            return PolygonTriggerGrab::none;
        }
        const auto* polygon = mapDocument.findPolygon(*polygonTriggerState.selected);
        if (!polygon || polygon->points.empty()) {
            return PolygonTriggerGrab::none;
        }
        polygonTriggerState.press = at;
        const auto& points = polygon->points;
        // The nearest point within the radius (WorldBuilder's poly_pickPoint).
        int nearest = -1;
        float nearestDistance = pickRadius;
        for (std::size_t i = 0; i < points.size(); ++i) {
            const auto distance = std::hypot(at.x - float(points.at(i)[0]), at.y - float(points.at(i)[1]));
            if (distance <= nearestDistance) {
                nearest = int(i);
                nearestDistance = distance;
            }
        }
        if (nearest >= 0) {
            polygonTriggerState.point = nearest;
            return PolygonTriggerGrab::point;
        }
        // An edge: the new point goes between its two ends (poly_getInsertIndex).
        int edge = -1;
        float edgeDistance = pickRadius;
        for (std::size_t i = 0; i < points.size(); ++i) {
            const auto distance = distanceToSegment(at, points.at(i), points.at((i + 1) % points.size()));
            if (distance <= edgeDistance) {
                edge = int(i);
                edgeDistance = distance;
            }
        }
        if (edge >= 0) {
            polygonTriggerState.point = edge + 1;
            return PolygonTriggerGrab::insert;
        }
        if (inside(*polygon, at)) {
            polygonTriggerState.point = -1;
            return PolygonTriggerGrab::move;
        }
        return PolygonTriggerGrab::none;
    }

    PolygonTriggerOutcome PolygonTriggerEditor::release(MapDocument& mapDocument,
                                                        PolygonTriggerState& polygonTriggerState,
                                                        PolygonTriggerGrab polygonTriggerGrab,
                                                        Point drag) const {
        if (!polygonTriggerState.selected) {
            return PolygonTriggerOutcome{};
        }
        const auto id = *polygonTriggerState.selected;
        const auto* polygon = mapDocument.findPolygon(id);
        if (!polygon) {
            return PolygonTriggerOutcome{};
        }
        const auto index = polygonTriggerState.point;
        switch (polygonTriggerGrab) {
            case PolygonTriggerGrab::point: {
                if (drag.x == 0 && drag.y == 0) {
                    return PolygonTriggerOutcome{true, "", false};  // a click: the point is selected
                }
                const auto& point = polygon->points.at(std::size_t(index));
                const Point to{float(point[0]) + drag.x, float(point[1]) + drag.y};
                return this->apply(MovePolygonTriggerPoint{id, index, to}, mapDocument, polygonTriggerState);
            }
            case PolygonTriggerGrab::insert: {
                const Point to{polygonTriggerState.press.x + drag.x, polygonTriggerState.press.y + drag.y};
                return this->apply(InsertPolygonTriggerPoint{id, index, to}, mapDocument, polygonTriggerState);
            }
            case PolygonTriggerGrab::move:
                if (drag.x == 0 && drag.y == 0) {
                    return PolygonTriggerOutcome{true, "", false};
                }
                return this->apply(MovePolygonTrigger{id, drag}, mapDocument, polygonTriggerState);
            case PolygonTriggerGrab::none:
                break;
        }
        return PolygonTriggerOutcome{};
    }

    PolygonTriggerOutcome PolygonTriggerEditor::addDraftPoint(MapDocument& mapDocument,
                                                              PolygonTriggerState& polygonTriggerState,
                                                              Point at,
                                                              float pickRadius) const {
        auto& draft = polygonTriggerState.draft;
        if (draft.size() >= 3 && std::hypot(at.x - draft.front().x, at.y - draft.front().y) <= pickRadius) {
            return this->apply(ClosePolygonTrigger{}, mapDocument, polygonTriggerState);
        }
        if (!draft.empty() && std::hypot(at.x - draft.back().x, at.y - draft.back().y) < 1) {
            return refused("That is the last point: right-click somewhere else");
        }
        draft.push_back(at);
        if (draft.size() < 3) {
            return done("Point " + std::to_string(draft.size()) + ": right-click the next one");
        }
        return done("Point " + std::to_string(draft.size()) +
                    ": right-click the next one, or the first point (or Close) to make the polygon trigger");
    }

    PolygonTriggerOutcome PolygonTriggerEditor::deleteSelected(MapDocument& mapDocument,
                                                               PolygonTriggerState& polygonTriggerState) const {
        if (!polygonTriggerState.selected) {
            return PolygonTriggerOutcome{};
        }
        const auto id = *polygonTriggerState.selected;
        if (polygonTriggerState.point >= 0) {
            return this->apply(DeletePolygonTriggerPoint{id, polygonTriggerState.point},
                               mapDocument,
                               polygonTriggerState);
        }
        return this->apply(DeletePolygonTrigger{id}, mapDocument, polygonTriggerState);
    }

    std::optional<std::int32_t>
    PolygonTriggerEditor::polygonAt(const MapDocument& mapDocument, Point at, bool waterOnly) const {
        std::optional<std::int32_t> found;
        double smallest = std::numeric_limits<double>::max();
        for (const auto& polygon: mapDocument.map().polygons) {
            if (polygon.points.size() < 3 || (waterOnly && !polygon.water) || !inside(polygon, at)) {
                continue;
            }
            const auto size = area(polygon);
            if (size < smallest) {
                smallest = size;
                found = polygon.id;
            }
        }
        return found;
    }

    void PolygonTriggerEditor::prune(const MapDocument& mapDocument, PolygonTriggerState& polygonTriggerState) const {
        if (!polygonTriggerState.selected) {
            return;
        }
        const auto* polygon = mapDocument.findPolygon(*polygonTriggerState.selected);
        if (!polygon) {
            polygonTriggerState.selected.reset();
            polygonTriggerState.point = -1;
        } else if (polygonTriggerState.point >= int(polygon->points.size())) {
            polygonTriggerState.point = -1;
        }
    }
}
