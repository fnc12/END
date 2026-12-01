#pragma once

#include "trigger_line.h"

#include "end_triggers/function_table.h"

#include <string>

namespace end_editor {

    // The text form of one line, as the line's row and a commented-out line hold it: "unit.dies()",
    // "TensionPoints >= 100", "set X = 1", "if X > 1" (an if's header, without its blocks), "// text".
    class LinePrinter {
      public:
        explicit LinePrinter(const etg::FunctionTable& functionTable = etg::builtInFunctionTable());

        std::string print(const etg::Event& event) const;

        std::string print(const etg::Condition& condition) const;

        std::string print(const etg::Action& action) const;

        std::string print(const etg::Comment& comment) const;

        std::string print(const TriggerLine& triggerLine) const;

      private:
        const etg::FunctionTable& functionTable;
    };
}
