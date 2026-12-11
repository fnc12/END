#pragma once

#include "process.h"

#include <string>
#include <vector>

namespace etg {

    // A process restored from a save (ProcessMapper::restore), and what in it the save did not hold and so has the
    // new game's value: "variable \"Tension\"", "trigger \"Calm\"" (for the log).
    struct RestoredProcess {
        Process process;
        std::vector<std::string> newGameValues;

        bool operator==(const RestoredProcess&) const = default;
    };
}
