#pragma once

#include <cstdint>

namespace etg {

    // The version of the compiler, the instruction set and the virtual machine's rules (the
    // instruction budget, the order of a pass). A bytecode cache entry of another version is not used.
    inline constexpr std::uint32_t virtualMachineVersion = 1;

    // The instructions one run of a trigger may execute (END-TRIGGERS-DESIGN.md 9.5).
    inline constexpr std::uint32_t defaultInstructionBudget = 100000;

    // The queued events one pass handles at most; the rest wait for the next pass.
    inline constexpr std::uint32_t maximumEventsPerPass = 4096;
}
