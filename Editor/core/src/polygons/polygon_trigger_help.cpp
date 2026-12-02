#include "polygons/polygon_trigger_help.h"

namespace end_editor {

    std::vector<PolygonTriggerTerm> PolygonTriggerHelp::terms() const {
        return {
            PolygonTriggerTerm{
                "polygon_trigger",
                "Polygon trigger",
                "A named outline on the map: the engine's PolygonTrigger, saved in the map's PolygonTriggers chunk "
                "with an id, a name and its points (whole world units: x, y and a height). The game uses it three "
                "ways: scripts and END triggers ask whether objects are inside it (the scripts call it a trigger "
                "area, the triggers area(\"Name\")); with the water flag it is a water area; with the river flag "
                "too, a river. A point is inside when a line from it crosses the outline an odd number of times "
                "(PolygonTrigger::pointInTrigger), so it needs three points or more. The game finds one by its name "
                "and takes the first of that name (TerrainLogic::getTriggerAreaByName), so a name is used once: "
                "like WorldBuilder, not by another polygon trigger or a waypoint."},
            PolygonTriggerTerm{"area",
                               "Area",
                               "A polygon trigger without the water flag. Only scripts and triggers use it (\"is "
                               "inside area\", area(\"Name\")); the game does not draw it."},
            PolygonTriggerTerm{
                "water",
                "Water area",
                "A polygon trigger with the water flag (m_isWaterArea): the game draws water over it, flat at the "
                "height of its first point (W3DWater's renderWater), and what is there below that height is in the "
                "water (TerrainLogic::getWaterHandle). Scripts can still ask what is inside it. The flag is shown, "
                "not changed here: a water area's height and look belong to a water tool the editor does not have "
                "yet. Its points can be moved; they keep the water's height."},
            PolygonTriggerTerm{
                "river",
                "River",
                "A water area with the river flag too (m_isRiver): the game draws it as a flowing river "
                "(W3DWater's drawRiverWater), its points being the two banks in WorldBuilder's river layout, each at "
                "its own height, the water flowing from the river start. Shown, not changed here."},
            PolygonTriggerTerm{"river_start",
                               "River start",
                               "m_riverStart: the point where a river's water starts (W3DWater's drawRiverWater "
                               "counts the banks from it). Used only when the river flag is set."},
            PolygonTriggerTerm{"layer",
                               "Layer",
                               "m_layerName (saved since Zero Hour): WorldBuilder's layer, to show and hide groups "
                               "of things there. The game does not use it. Kept as it is; new ones have none."},
            PolygonTriggerTerm{"id",
                               "Id",
                               "m_triggerID: a whole number of its own on the map; a saved game refers to the "
                               "polygon triggers by it (GameLogic::xfer). A new one gets one past the largest."},
        };
    }
}
