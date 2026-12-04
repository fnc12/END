#pragma once

#include "map_document.h"
#include "polygons/polygon_trigger_editor.h"
#include "polygons/polygon_trigger_outcome.h"
#include "polygons/polygon_trigger_state.h"
#include "water/commands/water_edit.h"
#include "water/water_tool_state.h"
#include "water/water_tracer.h"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace end_editor {

    // The rules of the map's water, as the engine reads it and WorldBuilder's water tool makes it: a
    // water area is a polygon trigger with the water flag, its height is the z of its points (the
    // engine uses point 0's, WorldBuilder gives every point the same), whole world units. What is
    // below that height inside the outline is in the water (TerrainLogic::isUnderwater), so the coast
    // is where the ground rises above it. A water area is found by its name, which is unique among the
    // polygon triggers and waypoints (PolygonTriggerEditor). Rivers (the river flag) are kept as they
    // are: their banks have heights of their own, and the editor does not edit rivers yet.
    class WaterEditor {
      public:
        // One water command on the open map: water.area, water.fill, water.height (the tool and its
        // settings, which need no map, are the map editor's). The water area made or changed is selected.
        PolygonTriggerOutcome
        run(const WaterEdit& waterEdit, MapDocument& mapDocument, PolygonTriggerState& polygonTriggerState) const;

        // The water tool's right click in fill mode: a new water area traced around the point at the
        // tool's height ("Water Area <id>").
        PolygonTriggerOutcome fillAt(MapDocument& mapDocument,
                                     PolygonTriggerState& polygonTriggerState,
                                     const WaterToolState& waterToolState,
                                     PolygonPoint at) const;

        // A height of a command in whole world units, as WorldBuilder keeps water heights (floor(h + 0.5)).
        std::int32_t wholeHeight(float height) const;

      private:
        PolygonTriggerOutcome apply(const SetWaterArea& setWaterArea,
                                    MapDocument& mapDocument,
                                    PolygonTriggerState& polygonTriggerState) const;

        PolygonTriggerOutcome apply(const FillWaterArea& fillWaterArea,
                                    MapDocument& mapDocument,
                                    PolygonTriggerState& polygonTriggerState) const;

        PolygonTriggerOutcome apply(const SetWaterHeight& setWaterHeight,
                                    MapDocument& mapDocument,
                                    PolygonTriggerState& polygonTriggerState) const;

        // A water area of this name gets these points (made when there is none), and is selected.
        PolygonTriggerOutcome place(MapDocument& mapDocument,
                                    PolygonTriggerState& polygonTriggerState,
                                    std::string name,
                                    std::vector<std::array<std::int32_t, 3>> points,
                                    std::string_view how) const;

        // A water fill at a point (the agent's water.fill and the tool's right click).
        PolygonTriggerOutcome fill(MapDocument& mapDocument,
                                   PolygonTriggerState& polygonTriggerState,
                                   std::string name,
                                   PolygonPoint at,
                                   std::int32_t height,
                                   float spacing) const;

        // The polygon trigger of this name, nullptr when there is none.
        const MapPolygon* named(const MapDocument& mapDocument, std::string_view name) const;

        PolygonTriggerEditor polygonTriggerEditor;
        WaterTracer waterTracer;
    };
}
