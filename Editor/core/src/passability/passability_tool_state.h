#pragma once

#include "passability/passability_mode.h"

namespace end_editor {

    // The passability tool's settings (a part of MapEditor::State, the map_editor row): what the brush paints
    // (passable or impassable; impassable at first, like WorldBuilder's) and whether the overlay of the stored
    // bits is on (terrain.passability_overlay). The brush is the height tools' (shape and width; no feather,
    // like WorldBuilder's tile tools).
    struct PassabilityToolState {
        PassabilityMode passabilityMode = PassabilityMode::impassable;
        bool shown = false;

        bool operator==(const PassabilityToolState&) const = default;
    };
}
