#pragma once

#include "saved_suspended_run.h"
#include "saved_trigger.h"
#include "saved_variable.h"

#include <string>
#include <vector>

namespace etg {

    // The process as a save game keeps it (END-TRIGGERS-DESIGN.md 9.8): keyed by names, not by the
    // places of the program, so that a save outlives a new build of the compiler or the virtual machine
    // (ProcessMapper). The hash of the program that ran it tells whether the program is still the same.
    struct SavedProcess {
        std::string programHash;
        std::vector<SavedVariable> variables;
        std::vector<SavedTrigger> triggers;
        bool mapInitialized = false;
        std::vector<SavedSuspendedRun> suspendedRuns;

        bool operator==(const SavedProcess&) const = default;
    };
}
