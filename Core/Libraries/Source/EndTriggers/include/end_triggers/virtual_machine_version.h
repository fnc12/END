#pragma once

#include <cstdint>

namespace etg {

    // The version of the compiler, the instruction set and the virtual machine's rules (the
    // instruction budget, the order of a pass, when engine events run). A bytecode cache entry of
    // another version is not used. 2: engine events run their triggers when they are raised, not in
    // the next pass.
    inline constexpr std::uint32_t virtualMachineVersion = 2;

    // The instructions one run of a trigger may execute (END-TRIGGERS-DESIGN.md 9.5).
    inline constexpr std::uint32_t defaultInstructionBudget = 100000;

    // The runs that may be in progress at once (END-TRIGGERS-DESIGN.md 9.1): an engine event raised
    // inside this many nested runs runs no trigger, and the innermost run fails with
    // RuntimeErrorKind::eventDepth.
    inline constexpr std::uint32_t maximumNestedRuns = 8;
}
