#include "new_map/start_position_editor.h"

#include "map_file.h"

#include <cmath>
#include <string>
#include <sstream>

namespace end_editor {

    namespace {
        std::string waypointName(int start) {
            return "Player_" + std::to_string(start) + "_Start";
        }

        std::string number(float value) {
            std::ostringstream stream;
            stream << value;
            return stream.str();
        }
    }

    std::array<float, 4> StartPositionEditor::playable(const MapDocument& mapDocument) const {
        const auto& terrain = mapDocument.terrain();
        if (terrain.boundaries.empty()) {
            const auto border = float(terrain.border);
            return {0,
                    0,
                    (float(terrain.width - 1) - 2 * border) * mapXYFactor,
                    (float(terrain.height - 1) - 2 * border) * mapXYFactor};
        }
        const auto& boundary = terrain.boundaries.at(0);
        return {0, 0, float(boundary.x) * mapXYFactor, float(boundary.y) * mapXYFactor};
    }

    StartPositionOutcome StartPositionEditor::run(const StartPositionEdit& startPositionEdit,
                                                  MapDocument& mapDocument) const {
        return std::visit(
            [&](const auto& edit) {
                return this->apply(edit, mapDocument);
            },
            startPositionEdit);
    }

    StartPositionOutcome StartPositionEditor::apply(const SetStartPosition& setStartPosition,
                                                    MapDocument& mapDocument) const {
        const auto area = this->playable(mapDocument);
        const auto& at = setStartPosition.at;
        if (at.x < area.at(0) || at.y < area.at(1) || at.x > area.at(2) || at.y > area.at(3)) {
            return StartPositionOutcome{false,
                                        "A start position goes inside the playable area (x 0 to " + number(area.at(2)) +
                                            ", y 0 to " + number(area.at(3)) + ")",
                                        true,
                                        0};
        }
        const auto start = setStartPosition.start;
        const auto name = waypointName(start);
        if (const auto id = mapDocument.startWaypoint(start)) {
            if (!mapDocument.move(id, at.x, at.y)) {
                return StartPositionOutcome{false, name + " is there already", false, id};
            }
            return StartPositionOutcome{true,
                                        "Start position " + std::to_string(start) + " (" + name + ") moved to " +
                                            number(at.x) + ", " + number(at.y),
                                        false,
                                        id};
        }
        const auto count = mapDocument.startPositions();
        if (start != count + 1) {
            return StartPositionOutcome{
                false,
                "The game counts start positions from 1 up to the first one missing: this map has " +
                    std::to_string(count) + ", so the next one is " + std::to_string(count + 1),
                true,
                0};
        }
        const auto id = mapDocument.placeNamedWaypoint(at.x, at.y, name);
        return StartPositionOutcome{true,
                                    "Start position " + std::to_string(start) + " (" + name + ") placed at " +
                                        number(at.x) + ", " + number(at.y),
                                    false,
                                    id};
    }

    StartPositionOutcome StartPositionEditor::apply(const SetStartPositionCount& setStartPositionCount,
                                                    MapDocument& mapDocument) const {
        const auto count = setStartPositionCount.count;
        const auto current = mapDocument.startPositions();
        if (count == current) {
            return StartPositionOutcome{false,
                                        "The map has " + std::to_string(count) + " start positions already",
                                        false,
                                        0};
        }
        StartPositionOutcome outcome{true, "", false, 0};
        mapDocument.begin();
        // 1..count each once (the missing ones on the ring), and none past the count: a waypoint of a
        // higher number beyond a gap would be counted as soon as the gap is filled.
        const auto area = this->playable(mapDocument);
        for (int start = 1; start <= count; ++start) {
            if (mapDocument.startWaypoint(start) == 0) {
                const auto at = this->startPositionRing.position(start, count, area);
                outcome.waypoint = mapDocument.placeNamedWaypoint(at.x, at.y, waypointName(start));
            }
        }
        for (int start = count + 1; start <= 8; ++start) {
            // Every waypoint of that name: the game takes the first, a second one would count again.
            while (const auto id = mapDocument.startWaypoint(start)) {
                mapDocument.remove(id);
            }
        }
        mapDocument.commit();
        outcome.note = "The map has " + std::to_string(count) + " start position" + (count == 1 ? "" : "s") +
                       " now (it had " + std::to_string(current) + ")";
        if (count < 2) {
            outcome.note += "; with fewer than two it is not in the game's skirmish and multiplayer lists";
        }
        return outcome;
    }
}
