#pragma once

#include "trigger_error_line_result.h"

#include "end_triggers/runtime_error_kind.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace end_editor {

    // Reads one line of the game's output (play.log) as the machine-readable report of an END
    // trigger runtime error (etg::RuntimeErrorPrinter::logLine, END-TRIGGERS-DESIGN.md 9.9):
    //   TRIGGER_ERROR frame=300 trigger="Overflows" path=actions/0 line=7 column=15 length=10
    //   kind=overflow message="Trigger \"Overflows\" failed: ..."
    // Fields are `name=value`, separated by spaces; a text is in quotes with the text form's
    // escapes (\" and \\) and must be UTF-8. Every field above is needed once; a field it does not
    // know is skipped (a later game may say more). Anything else is refused with the reason, never
    // half read. A \r at the end (a Windows log) is not part of the line.
    class TriggerErrorLineParser {
      public:
        TriggerErrorLineResult parse(std::string_view line) const;

      private:
        // A quoted text at the start of `rest`, which moves past it; nullopt when it is not closed
        // or has another escape.
        std::optional<std::string> quotedText(std::string_view& rest) const;

        // A whole non-negative decimal number that fits.
        std::optional<std::uint32_t> number(std::string_view text) const;

        std::optional<etg::RuntimeErrorKind> runtimeErrorKind(std::string_view name) const;
    };
}
