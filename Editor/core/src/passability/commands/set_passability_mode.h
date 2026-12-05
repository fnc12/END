#pragma once

#include "passability/passability_mode.h"

namespace end_editor {

    // "terrain.passability_mode\t<passable|impassable>": what the Passability brush paints (WorldBuilder's
    // Passable / Impassable buttons; impassable at first, as there).
    struct SetPassabilityMode {
        PassabilityMode passabilityMode = PassabilityMode::impassable;

        bool operator==(const SetPassabilityMode&) const = default;
    };
}
