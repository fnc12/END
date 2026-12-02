#pragma once

// The virtual machine (END-TRIGGERS-DESIGN.md 9): runs a Program on a Process. A pass, once per logic
// frame: the map initialization triggers in the first pass, then the queued engine events in the
// order they were raised, then the periodic events due in this frame; for each event the triggers
// that are on and listen to it, in file order. A run executes the trigger's conditions and, when all
// of them hold, its actions. Arithmetic traps on overflow (+ - * and unary -) and wraps for &+ &- &*;
// a division by zero, a value or argument out of its range and running out of the instruction
// budget are runtime errors too: the run is aborted at the failing instruction (what ran before stays
// done), the trigger is marked failed with its first error, stays on and runs again at its next
// event. No floats, no unordered containers: every client computes the same.

#include "engine_functions.h"
#include "event_responses.h"
#include "function_table.h"
#include "links.h"
#include "pass_result.h"
#include "process.h"
#include "program.h"
#include "runtime_error.h"
#include "start_result.h"
#include "virtual_machine_version.h"

#include <cstdint>
#include <optional>

namespace etg {

    class VirtualMachine {
      public:
        explicit VirtualMachine(const FunctionTable& functionTable = builtInFunctionTable(),
                                std::uint32_t instructionBudget = defaultInstructionBudget);

        // A new process: every trigger on or off as the file says, the start values of the variables
        // and of the predefined variables applied (the engine values are written now).
        StartResult start(const Program& program, const Links& links, EngineFunctions& engineFunctions) const;

        // One pass at a logic frame.
        PassResult runPass(const Program& program,
                           const Links& links,
                           Process& process,
                           EngineFunctions& engineFunctions,
                           std::uint32_t frame) const;

        // One run of a trigger with the responses of its event, whatever its events (the pass calls
        // it, and the tests). Nothing runs when the trigger is off or disabled. A runtime error marks
        // the trigger failed (when it is not yet) and is returned.
        std::optional<RuntimeError> runTrigger(const Program& program,
                                               const Links& links,
                                               Process& process,
                                               EngineFunctions& engineFunctions,
                                               std::uint32_t triggerIndex,
                                               const EventResponses& eventResponses,
                                               std::uint32_t frame) const;

      private:
        const FunctionTable& functionTable;
        std::uint32_t instructionBudget;
    };
}
