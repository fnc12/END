#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace etg {

    // Why a run of a trigger was aborted (END-TRIGGERS-DESIGN.md 10.3).
    enum class RuntimeErrorKind : std::uint8_t {
        overflow,  // + - * or unary - out of int32, INT32_MIN / -1, INT32_MIN % -1
        divisionByZero,
        outOfRange,  // a predefined variable written, or an argument given, outside its range
        noSuchEntry,  // a predefined variable read or written with keys that have no value
        instructionBudget,  // the run executed more instructions than its budget
        eventDepth,  // an action raised an engine event inside maximumNestedRuns nested runs
        tooManyWaits,  // a wait while maximumSuspendedRuns runs wait already
    };

    // The name of the kind in machine-readable lines: overflow, division_by_zero, out_of_range,
    // no_such_entry, instruction_budget, event_depth, too_many_waits.
    std::string_view runtimeErrorKindName(RuntimeErrorKind runtimeErrorKind);

    // The kind a name of runtimeErrorKindName() stands for; none when it names no kind.
    std::optional<RuntimeErrorKind> runtimeErrorKindFromName(std::string_view name);
}
