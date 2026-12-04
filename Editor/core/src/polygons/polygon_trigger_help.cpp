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
                "height of its first point (W3DWater's renderWater). A point is in the water when the ground there is "
                "below that height (TerrainLogic::isUnderwater; where water areas overlap, the highest counts), so the "
                "coast is where the ground rises above the water, not the outline: one water area may cover a whole "
                "sea and its islands stay dry. The pathfinder makes a cell water when a corner of it is under water "
                "(CELL_WATER): a unit whose Locomotor has only GROUND surfaces cannot go there, one with WATER "
                "(a boat, a hovercraft) can. Scripts can still ask what is inside it. The Water tool makes them; its "
                "points can be moved and keep the water's height."},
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
            PolygonTriggerTerm{
                "water_tool",
                "Water tool",
                "Makes water areas, like WorldBuilder's water tool. Area: right-click the outline's points, then the "
                "first one again (or Close); every point gets the tool's height. Fill: right-click ground that is "
                "under the tool's height, and the outline is traced where the water meets the ground around it. With "
                "the tool the water areas are drawn and a click selects one; drag its points to change the outline."},
            PolygonTriggerTerm{
                "water_fill",
                "Water fill",
                "WorldBuilder's fill (WaterTool::fillTheArea): from the click it goes west to the first ground above "
                "the water, then follows the line where the water's height meets the terrain all around, cell by "
                "cell, along the map's edge where the water reaches it. The points are about 20 units apart "
                "(WorldBuilder's spacing). It finds one connected body of water; a lake behind a ridge needs a fill "
                "of its own."},
            PolygonTriggerTerm{
                "water_height",
                "Water height",
                "The height of a water area's surface in world units (0 to 159; the ground goes from 0 to 159.375 in "
                "steps of 0.625). The map file keeps a height on every point, whole numbers; the game uses the first "
                "point's (TerrainLogic::getWaterHeight), and WorldBuilder gives them all the same, as the editor "
                "does. Raising it floods more of the ground around; lowering it brings the coast in."},
            PolygonTriggerTerm{"id",
                               "Id",
                               "m_triggerID: a whole number of its own on the map; a saved game refers to the "
                               "polygon triggers by it (GameLogic::xfer). A new one gets one past the largest."},
        };
    }
}
