#pragma once

// The compiled trigger set (END-TRIGGERS-DESIGN.md 5.1, 9.6): passive and immutable from load to the
// end of the game, the same on every client (the compiler is deterministic). Everything that changes
// while the game runs is in the Process; the engine values of names are in the Links.

#include "instruction.h"
#include "instruction_source.h"
#include "link_request.h"
#include "program_trigger.h"
#include "program_variable.h"
#include "text_constant.h"

#include <cstdint>
#include <vector>

namespace etg {

    struct Program {
        std::vector<Instruction> instructions;
        std::vector<InstructionSource> instructionSources;
        std::vector<TextConstant> textConstants;
        std::vector<LinkRequest> linkRequests;
        std::vector<ProgramVariable> programVariables;
        std::vector<ProgramTrigger> programTriggers;
        std::uint32_t initializationEntry = 0;  // the start values of the variables and predefined variables
        std::uint32_t registerCount = 1;  // the registers a run needs

        bool operator==(const Program&) const = default;
    };
}
