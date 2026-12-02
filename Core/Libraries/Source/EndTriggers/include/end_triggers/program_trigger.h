#pragma once

#include "trigger_event.h"

#include <cstdint>
#include <string>
#include <vector>

namespace etg {

    // A trigger of the program, in file order: its events and where its code starts. A disabled
    // trigger (WC3 "Enabled" off) has no events and no code of its own, so it never runs, but it
    // keeps its place (trigger("Name") is its index).
    struct ProgramTrigger {
        std::string name;
        bool enabled = true;
        bool initiallyOn = true;
        std::vector<TriggerEvent> triggerEvents;
        std::uint32_t conditionsEntry = 0;  // a run starts here
        std::uint32_t actionsEntry = 0;  // reached when every condition holds

        bool operator==(const ProgramTrigger&) const = default;
    };
}
