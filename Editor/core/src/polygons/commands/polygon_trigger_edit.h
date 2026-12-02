#pragma once

// The polygon trigger commands, "polygon.*" and "placement.polygon", as typed values: read once at
// the C ABI boundary (PolygonTriggerCommandParser), run by the map editor (PolygonTriggerEditor). Each
// edit is one undo step of the map's history.

#include "close_polygon_trigger.h"
#include "create_polygon_trigger.h"
#include "delete_polygon_trigger.h"
#include "delete_polygon_trigger_point.h"
#include "insert_polygon_trigger_point.h"
#include "move_polygon_trigger.h"
#include "move_polygon_trigger_point.h"
#include "rename_polygon_trigger.h"
#include "select_polygon_trigger.h"
#include "set_polygon_trigger_points.h"
#include "show_polygon_triggers.h"
#include "use_polygon_trigger_tool.h"

#include <variant>

namespace end_editor {

    using PolygonTriggerEdit = std::variant<CreatePolygonTrigger,
                                            SetPolygonTriggerPoints,
                                            MovePolygonTriggerPoint,
                                            InsertPolygonTriggerPoint,
                                            DeletePolygonTriggerPoint,
                                            MovePolygonTrigger,
                                            RenamePolygonTrigger,
                                            DeletePolygonTrigger,
                                            SelectPolygonTrigger,
                                            ShowPolygonTriggers,
                                            ClosePolygonTrigger,
                                            UsePolygonTriggerTool>;
}
