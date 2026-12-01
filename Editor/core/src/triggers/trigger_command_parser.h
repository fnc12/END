#pragma once

#include "commands.h"
#include "commands/trigger_edit.h"

#include "end_triggers/function_table.h"

#include <string_view>
#include <variant>

namespace end_editor {

    // Reads a "triggers.*" command once, at the C ABI boundary (commands::parse hands it over):
    // its paths, and every expression, line and trigger text it carries, parsed into the trigger
    // model. A malformed one is refused with its error before anything runs; a text that does not
    // parse is refused with where (commands::Error::sourceSpan). The last argument of a command
    // is the rest of the text, tabs included.
    class TriggerCommandParser {
      public:
        explicit TriggerCommandParser(const etg::FunctionTable& functionTable = etg::builtInFunctionTable());

        // `name` is the whole command name ("triggers.add"), `arguments` the text after its tab.
        std::variant<TriggerEdit, commands::Error> parse(std::string_view name, std::string_view arguments) const;

      private:
        const etg::FunctionTable& functionTable;
    };
}
