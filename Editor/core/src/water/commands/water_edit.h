#pragma once

// The water commands, "water.*" and "terrain.tool\twater", as typed values: read once at the C ABI
// boundary (WaterCommandParser), run by the map editor (WaterEditor). A water area is a polygon
// trigger with the water flag, so its edits are polygon trigger edits of the map's one undo history.

#include "choose_water_tool_mode.h"
#include "fill_water_area.h"
#include "set_water_area.h"
#include "set_water_height.h"
#include "set_water_tool_height.h"
#include "use_water_tool.h"

#include <variant>

namespace end_editor {

    using WaterEdit = std::
        variant<SetWaterArea, FillWaterArea, SetWaterHeight, UseWaterTool, ChooseWaterToolMode, SetWaterToolHeight>;
}
