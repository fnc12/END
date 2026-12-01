#pragma once

#include "trigger_line.h"
#include "trigger_section.h"

#include "end_triggers/error.h"
#include "end_triggers/function_table.h"

#include <string_view>
#include <variant>

namespace end_editor {

    // Reads one line of the text form for a section of a trigger, with the language's own parser:
    // the line is put into a trigger of its own and read there, so a line means exactly what it
    // means in a trigger's text. "if <condition>" (no braces) is an if with empty blocks. An error's
    // position is in the line (line 1).
    class LineParser {
      public:
        explicit LineParser(const etg::FunctionTable& functionTable = etg::builtInFunctionTable());

        std::variant<TriggerLine, etg::Error> parse(TriggerSection triggerSection, std::string_view text) const;

      private:
        const etg::FunctionTable& functionTable;
    };
}
