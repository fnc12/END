#pragma once

#include "end_triggers/arithmetic.h"
#include "end_triggers/engine_functions.h"
#include "end_triggers/event_responses.h"
#include "end_triggers/function_table.h"
#include "end_triggers/links.h"
#include "end_triggers/process.h"
#include "end_triggers/program.h"
#include "end_triggers/run_nesting.h"
#include "end_triggers/runtime_error.h"

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace etg {

    // One run of code of a program (a trigger's, or the start values): the program counter, the
    // registers and the event being handled live here, in a plain object, never on the C++ stack of
    // nested calls (END-TRIGGERS-DESIGN.md 6.4). Its own nesting lives in RunNesting: an engine call
    // may run the triggers of an event it raised inside this run (9.1). A wait of a trigger's run ends the run there and
    // keeps it in the process (Process::suspendedRuns) to resume later (END-SANDWORM-PLAN.md 5.5).
    class ExecutionRun {
      public:
        ExecutionRun(const FunctionTable& functionTable,
                     std::uint32_t instructionBudget,
                     RunNesting& runNesting,
                     const Program& program,
                     const Links& links,
                     Process& process,
                     EngineFunctions& engineFunctions,
                     std::uint32_t frame,
                     std::optional<std::uint32_t> triggerIndex);

        // Runs from the entry to a halt, a wait or the first runtime error.
        std::optional<RuntimeError> run(std::uint32_t entryInstruction, const EventResponses& eventResponses);

      private:
        const FunctionTable& functionTable;
        std::uint32_t instructionBudget;
        RunNesting& runNesting;
        const Program& program;
        const Links& links;
        Process& process;
        EngineFunctions& engineFunctions;
        std::uint32_t frame;
        // The trigger whose code runs (none: the start values, which never wait).
        std::optional<std::uint32_t> triggerIndex;
        Arithmetic arithmetic;
        std::vector<std::int32_t> registers;
        EventResponses eventResponses;
        std::uint32_t currentInstruction = 0;
        std::uint32_t nextInstruction = 0;
        bool halted = false;

        std::optional<RuntimeError> execute(const LoadInteger& loadInteger);

        std::optional<RuntimeError> execute(const LoadLink& loadLink);

        std::optional<RuntimeError> execute(const LoadVariable& loadVariable);

        std::optional<RuntimeError> execute(const StoreVariable& storeVariable);

        std::optional<RuntimeError> execute(const LoadPredefinedVariable& loadPredefinedVariable);

        std::optional<RuntimeError> execute(const StorePredefinedVariable& storePredefinedVariable);

        std::optional<RuntimeError> execute(const LoadEventResponse& loadEventResponse);

        std::optional<RuntimeError> execute(const ApplyBinaryOperator& applyBinaryOperator);

        std::optional<RuntimeError> execute(const ApplyUnaryOperator& applyUnaryOperator);

        std::optional<RuntimeError> execute(const ApplyFixedOperator& applyFixedOperator);

        std::optional<RuntimeError> execute(const Jump& jump);

        std::optional<RuntimeError> execute(const JumpIfFalse& jumpIfFalse);

        std::optional<RuntimeError> execute(const JumpIfTrue& jumpIfTrue);

        std::optional<RuntimeError> execute(const CallFunction& callFunction);

        std::optional<RuntimeError> execute(const Halt& halt);

        // A wait: the run is kept to resume after it, and ends here.
        std::optional<RuntimeError> execute(const Suspend& suspend);

        // The builtins the virtual machine computes itself: min, max, clamp, distance, fixed(n), trigger.enable.
        std::int32_t callBuiltin(Builtin builtin, std::span<const std::int32_t> arguments);

        RuntimeError
        runtimeError(RuntimeErrorKind runtimeErrorKind, std::int32_t firstOperand, std::int32_t secondOperand) const;

        std::int32_t& registerAt(std::uint32_t registerIndex);

        // Registers first .. first + count, checked.
        std::span<const std::int32_t> registerRange(std::uint32_t firstRegister, std::uint32_t count);
    };
}
