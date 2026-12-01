#pragma once

#include "function_table.h"
#include "game.h"
#include "map_names.h"

namespace etg {

    // What the checker checks against: the map's game, its names and the function table.
    struct CheckOptions {
        Game game = Game::zeroHour;
        const MapNames* mapNames = nullptr;  // null: every name exists
        const FunctionTable* functionTable = nullptr;  // null: the built-in table
    };
}
