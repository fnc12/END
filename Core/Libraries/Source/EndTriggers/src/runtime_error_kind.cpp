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
        }
        return "unknown";
    }
}
