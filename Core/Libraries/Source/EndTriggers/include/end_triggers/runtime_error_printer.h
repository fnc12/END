#pragma once

// How a runtime error is reported (END-TRIGGERS-DESIGN.md 10.3). Client output only: the failed mark
// itself is logic state.

#include "function_table.h"
#include "program.h"
#include "runtime_error.h"

#include <optional>
#include <string>
#include <string_view>

namespace etg {

    class RuntimeErrorPrinter {
      public:
        explicit RuntimeErrorPrinter(const FunctionTable& functionTable = builtInFunctionTable());

        // For people: Trigger "Oil income" failed: integer overflow in actions/1 (set TensionLevel =
        // TensionLevel * 1000000: 3 * 1000000). An error of the start values names its line
        // (variables/0, initials/0) instead of a trigger.
        std::string describe(const Program& program, const RuntimeError& runtimeError) const;

        // One machine-readable line for the game's output (the editor reads it from play.log):
        // TRIGGER_ERROR frame=93 trigger="Oil income" path=actions/1 line=4 column=9 length=22
        // kind=overflow message="..." (texts quoted with the \" and \\ escapes of the text form; line
        // and column are in the trigger's own text, its map file row; trigger="" for a start value).
        std::string logLine(const Program& program, const RuntimeError& runtimeError) const;

      private:
        const FunctionTable& functionTable;

        // A text in quotes with the text form's escapes.
        std::string quoted(std::string_view text) const;

        const InstructionSource& sourceOf(const Program& program, const RuntimeError& runtimeError) const;

        std::string what(RuntimeErrorKind runtimeErrorKind) const;

        std::string rangeText(const std::optional<Range>& range) const;

        // The operation and its operands: "3000 * 1000000", "30000.0 * 2.0", "-(-2147483648)", "DepositAmount = -5
        // (allowed 0..100000)", "oil.set_income argument 2 = -5 (allowed 0..100000)".
        std::string operands(const Program& program, const RuntimeError& runtimeError) const;
    };
}
