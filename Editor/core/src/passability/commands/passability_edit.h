#pragma once

// The passability commands ("terrain.tool\tpassability", "terrain.passability_mode",
// "terrain.passability_overlay", and the command an AI uses: "terrain.passability") as typed values: read once
// at the C ABI boundary (PassabilityCommandParser), run by the map editor (PassabilityEditor). The last is one
// undo step of the map's history.

#include "paint_passability.h"
#include "set_passability_mode.h"
#include "show_passability.h"
#include "use_passability_tool.h"

#include <variant>

namespace end_editor {

    using PassabilityEdit = std::variant<UsePassabilityTool, SetPassabilityMode, ShowPassability, PaintPassability>;
}
