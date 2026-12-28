#pragma once

// The virtual machine (END-TRIGGERS-DESIGN.md 9): runs a Program on a Process. A pass, once per logic
// frame: the map initialization triggers in the first pass, then the periodic events due in this
// frame. An engine event (object.did_die) is not part of a pass: the engine raises it at the moment it
// happens (raiseEvent), and the triggers listening to it run then, while its event responses are
// live objects. For each event the triggers that are on and listen to it run in file order. A run
// executes the trigger's conditions and, when all of them hold, its actions. An action may raise an
// engine event, whose triggers then run inside that action, up to maximumNestedRuns runs in progress;
// an event raised deeper runs no trigger and fails the run that raised it (eventDepth). Arithmetic
// traps on overflow (+ - * and unary -) and wraps for &+ &- &*; a division by zero, a value or
// argument out of its range and running out of the instruction budget (per run) are runtime errors
// too: the run is aborted at the failing instruction (what ran before stays done), the trigger is
// marked failed with its first error, stays on and runs again at its next event. No floats, no
// unordered containers: every client computes the same.

#include "engine_functions.h"
#include "event_responses.h"
#include "function_id.h"
#include "function_table.h"
#include "links.h"
#include "pass_result.h"
#include "process.h"
#include "program.h"
#include "run_nesting.h"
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
        StartResult start(const Program& program, const Links& links, EngineFunctions& engineFunctions);

        // One pass at a logic frame: map.init (once), time.every, then the runs that wait until this frame
        // (wait(seconds)), in the order they were suspended, each from the line after its wait with its event's
        // responses (an object of them that is gone is no object).
        PassResult runPass(const Program& program,
                           const Links& links,
                           Process& process,
                           EngineFunctions& engineFunctions,
                           std::uint32_t frame);

        // An engine event (the function id of its event function) raised now with its responses: the
        // triggers that are on and listen to it run at once, in file order. Raised inside
        // maximumNestedRuns runs in progress, none runs (RunNesting).
        PassResult raiseEvent(const Program& program,
                              const Links& links,
                              Process& process,
                              EngineFunctions& engineFunctions,
                              FunctionId eventFunctionId,
                              const EventResponses& eventResponses,
                              std::uint32_t frame);

        // One run of a trigger with the responses of its event, whatever its events (the pass and
        // raiseEvent call it, and the tests). Nothing runs when the trigger is off or disabled. A
        // runtime error marks the trigger failed (when it is not yet) and is returned. A run that waits ends at its
        // wait with no error and is kept in the process (Process::suspendedRuns).
        std::optional<RuntimeError> runTrigger(const Program& program,
                                               const Links& links,
                                               Process& process,
                                               EngineFunctions& engineFunctions,
                                               std::uint32_t triggerIndex,
                                               const EventResponses& eventResponses,
                                               std::uint32_t frame);

        // The runs in progress now (0 between two runs).
        std::uint32_t nestedRuns() const;

      private:
        const FunctionTable& functionTable;
        std::uint32_t instructionBudget;
        RunNesting runNesting;

        // Runs every trigger that listens to an event (listens(triggerEvent) is true) with its
        // responses, in file order; each trigger once per matching events line.
        // A run of the trigger's code from an instruction (its conditions, or the line after a wait) with the
        // responses; a runtime error marks the trigger failed (when it is not yet) and is returned.
        std::optional<RuntimeError> runFrom(const Program& program,
                                            const Links& links,
                                            Process& process,
                                            EngineFunctions& engineFunctions,
                                            std::uint32_t triggerIndex,
                                            std::uint32_t entryInstruction,
                                            const EventResponses& eventResponses,
                                            std::uint32_t frame);

        // The runs that wait until this frame or before, resumed in the order they were suspended (a run they
        // suspend again waits after the others).
        PassResult resumeSuspendedRuns(const Program& program,
                                       const Links& links,
                                       Process& process,
                                       EngineFunctions& engineFunctions,
                                       std::uint32_t frame);

        // The object ID of an event's response after a wait: 0 (no object) when that object is gone.
        std::int32_t presentObject(EngineFunctions& engineFunctions, std::int32_t objectId) const;

        template<class Listens>
        PassResult runListening(const Program& program,
                                const Links& links,
                                Process& process,
                                EngineFunctions& engineFunctions,
                                const Listens& listens,
                                const EventResponses& eventResponses,
                                std::uint32_t frame);
    };
}
