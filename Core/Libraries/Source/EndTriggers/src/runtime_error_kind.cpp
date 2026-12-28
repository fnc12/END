#include "end_triggers/runtime_error_kind.h"

namespace etg {

    std::string_view runtimeErrorKindName(RuntimeErrorKind runtimeErrorKind) {
        switch (runtimeErrorKind) {
            case RuntimeErrorKind::overflow:
                return "overflow";
            case RuntimeErrorKind::divisionByZero:
                return "division_by_zero";
            case RuntimeErrorKind::outOfRange:
                return "out_of_range";
            case RuntimeErrorKind::noSuchEntry:
                return "no_such_entry";
            case RuntimeErrorKind::instructionBudget:
                return "instruction_budget";
            case RuntimeErrorKind::eventDepth:
                return "event_depth";
            case RuntimeErrorKind::tooManyWaits:
                return "too_many_waits";
        }
        return "unknown";
    }

    std::optional<RuntimeErrorKind> runtimeErrorKindFromName(std::string_view name) {
        for (RuntimeErrorKind runtimeErrorKind: {RuntimeErrorKind::overflow,
                                                 RuntimeErrorKind::divisionByZero,
                                                 RuntimeErrorKind::outOfRange,
                                                 RuntimeErrorKind::noSuchEntry,
                                                 RuntimeErrorKind::instructionBudget,
                                                 RuntimeErrorKind::eventDepth,
                                                 RuntimeErrorKind::tooManyWaits}) {
            if (runtimeErrorKindName(runtimeErrorKind) == name) {
                return runtimeErrorKind;
            }
        }
        return std::nullopt;
    }
}
