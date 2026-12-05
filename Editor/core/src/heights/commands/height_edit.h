#pragma once

// The height commands ("terrain.tool" of a height tool, "terrain.brush", "terrain.strength",
// "terrain.target", "terrain.smoothing", "terrain.ramp_width", and the shape commands "terrain.height",
// "terrain.smooth", "terrain.ramp", "terrain.heights") as typed values: read once at the C ABI boundary
// (HeightCommandParser), run by the map editor (HeightEditor). Each shape command is one undo step of the
// map's history.

#include "grid_heights.h"
#include "ramp_terrain.h"
#include "set_height_brush.h"
#include "set_height_strength.h"
#include "set_height_target.h"
#include "set_ramp_width.h"
#include "set_smoothing.h"
#include "shape_height.h"
#include "shape_smooth.h"
#include "use_height_tool.h"

#include <variant>

namespace end_editor {

    using HeightEdit = std::variant<UseHeightTool,
                                    SetHeightBrush,
                                    SetHeightStrength,
                                    SetHeightTarget,
                                    SetSmoothing,
                                    SetRampWidth,
                                    ShapeHeight,
                                    ShapeSmooth,
                                    RampTerrain,
                                    GridHeights>;
}
