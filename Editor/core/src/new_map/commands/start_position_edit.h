#pragma once

// The start position commands ("map.start", "map.starts") as typed values: read once at the C ABI
// boundary (NewMapCommandParser), run by the map editor (StartPositionEditor), one undo step each.

#include "set_start_position.h"
#include "set_start_position_count.h"

#include <variant>

namespace end_editor {

    using StartPositionEdit = std::variant<SetStartPosition, SetStartPositionCount>;
}
