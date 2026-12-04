#pragma once

#include "map_document.h"
#include "polygons/commands/polygon_trigger_edit.h"
#include "polygons/polygon_trigger_grab.h"
#include "polygons/polygon_trigger_outcome.h"
#include "polygons/polygon_trigger_state.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace end_editor {

    // The rules of editing the map's polygon triggers (the engine's PolygonTrigger, what scripts call
    // a trigger area and END triggers area("Name")), as WorldBuilder's PolygonTool edits them:
    // points are whole world units; a point of an area gets the ground's height under it, a water
    // area keeps its height (WorldBuilder keeps a water polygon's z); moving the whole polygon keeps
    // the heights. A name is unique among the polygon triggers and the waypoints (WorldBuilder's "Name
    // already in use": the engine finds an area by its name and takes the first one,
    // TerrainLogic::getTriggerAreaByName). A polygon trigger keeps three points or more (with fewer
    // it has no inside: PolygonTrigger::pointInTrigger is false everywhere). The water and river
    // flags, the river start and the layer are kept as they are: the editor does not change them.
    class PolygonTriggerEditor {
      public:
        using Point = PolygonPoint;

        // One polygon.* command on the open map (polygon.show and placement.polygon are the map
        // editor's: they need no map).
        PolygonTriggerOutcome run(const PolygonTriggerEdit& polygonTriggerEdit,
                                  MapDocument& mapDocument,
                                  PolygonTriggerState& polygonTriggerState) const;

        // A press at a ground point on the selected polygon trigger: a point within `pickRadius`
        // (world units), else an edge within it (where a point is inserted), else its inside. Sets
        // the state's point and press.
        PolygonTriggerGrab grab(const MapDocument& mapDocument,
                                PolygonTriggerState& polygonTriggerState,
                                Point at,
                                float pickRadius) const;

        // The end of a gesture that grabbed the selected polygon trigger, dragged by `drag`.
        PolygonTriggerOutcome release(MapDocument& mapDocument,
                                      PolygonTriggerState& polygonTriggerState,
                                      PolygonTriggerGrab polygonTriggerGrab,
                                      Point drag) const;

        // The polygon tool's right click: the next point of the one being drawn; on its first point
        // (within `pickRadius`) with three or more, it is made.
        PolygonTriggerOutcome addDraftPoint(MapDocument& mapDocument,
                                            PolygonTriggerState& polygonTriggerState,
                                            Point at,
                                            float pickRadius) const;

        // Delete: the selected point, else the selected polygon trigger.
        PolygonTriggerOutcome deleteSelected(MapDocument& mapDocument, PolygonTriggerState& polygonTriggerState) const;

        // The polygon trigger under a ground point (the smallest of those that hold it), none when
        // there is none; with `waterOnly` only water areas count (WorldBuilder's water tool picks only
        // those, PolygonTool::pickPolygon).
        std::optional<std::int32_t> polygonAt(const MapDocument& mapDocument, Point at, bool waterOnly) const;

        // Whether another polygon trigger (not `id`) or a waypoint has the name.
        bool nameTaken(const MapDocument& mapDocument, std::string_view name, std::int32_t id) const;

        // After an undo or redo: a selection the map no longer has is dropped.
        void prune(const MapDocument& mapDocument, PolygonTriggerState& polygonTriggerState) const;

      private:
        PolygonTriggerOutcome apply(const CreatePolygonTrigger& createPolygonTrigger,
                                    MapDocument& mapDocument,
                                    PolygonTriggerState& polygonTriggerState) const;

        PolygonTriggerOutcome apply(const SetPolygonTriggerPoints& setPolygonTriggerPoints,
                                    MapDocument& mapDocument,
                                    PolygonTriggerState& polygonTriggerState) const;

        PolygonTriggerOutcome apply(const MovePolygonTriggerPoint& movePolygonTriggerPoint,
                                    MapDocument& mapDocument,
                                    PolygonTriggerState& polygonTriggerState) const;

        PolygonTriggerOutcome apply(const InsertPolygonTriggerPoint& insertPolygonTriggerPoint,
                                    MapDocument& mapDocument,
                                    PolygonTriggerState& polygonTriggerState) const;

        PolygonTriggerOutcome apply(const DeletePolygonTriggerPoint& deletePolygonTriggerPoint,
                                    MapDocument& mapDocument,
                                    PolygonTriggerState& polygonTriggerState) const;

        PolygonTriggerOutcome apply(const MovePolygonTrigger& movePolygonTrigger,
                                    MapDocument& mapDocument,
                                    PolygonTriggerState& polygonTriggerState) const;

        PolygonTriggerOutcome apply(const RenamePolygonTrigger& renamePolygonTrigger,
                                    MapDocument& mapDocument,
                                    PolygonTriggerState& polygonTriggerState) const;

        PolygonTriggerOutcome apply(const DeletePolygonTrigger& deletePolygonTrigger,
                                    MapDocument& mapDocument,
                                    PolygonTriggerState& polygonTriggerState) const;

        PolygonTriggerOutcome apply(const SelectPolygonTrigger& selectPolygonTrigger,
                                    MapDocument& mapDocument,
                                    PolygonTriggerState& polygonTriggerState) const;

        PolygonTriggerOutcome apply(const ClosePolygonTrigger& closePolygonTrigger,
                                    MapDocument& mapDocument,
                                    PolygonTriggerState& polygonTriggerState) const;

        // Makes a new polygon trigger of these points and selects it: a water area at `waterHeight`
        // when there is one (the water tool's points), else an area.
        PolygonTriggerOutcome create(MapDocument& mapDocument,
                                     PolygonTriggerState& polygonTriggerState,
                                     std::string name,
                                     const std::vector<Point>& points,
                                     std::optional<std::int32_t> waterHeight) const;

        // A point of the polygon at a ground point: whole units, the ground's height (a water area:
        // `waterHeight`, the height of the point it replaces or of its first point).
        std::array<std::int32_t, 3> pointAt(const MapDocument& mapDocument,
                                            const MapPolygon& polygon,
                                            Point at,
                                            std::optional<std::int32_t> waterHeight) const;

        // "Area <id>" ("Water Area <id>" for a water area), the next number when that is taken
        // (WorldBuilder's default names).
        std::string defaultName(const MapDocument& mapDocument, bool water) const;

        std::string describe(const MapPolygon& polygon) const;
    };
}
