#pragma once

// The text form (END-TRIGGERS-DESIGN.md, 6): how a trigger is stored in the map file, what the
// editor's agent server reads and writes, and what reviewers read. Text is parsed once, at the
// boundary, into the typed tree; every node of it that is written somewhere is a Spanned with its
// position (spanned.h). The first error stops the parse and says where. Statements are one per line; ';' may separate several on one line.
// "//" starts a comment line. The printer (printer.h) writes the canonical form back.

#include "expression.h"
#include "function_table.h"
#include "node_comparator.h"
#include "parse_result.h"
#include "trigger.h"
#include "trigger_map.h"

#include <string_view>

namespace etg {

    class Parser {
      public:
        explicit Parser(const FunctionTable& functionTable = builtInFunctionTable());

        // A whole set: "etg N" (format version 1 or 2), then categories, variables, initial values and triggers.
        ParseResult<TriggerMap> parseTriggerMap(std::string_view text) const;

        // One trigger, trigger "Name" ... { ... }: a row of the map file.
        ParseResult<Trigger> parseTrigger(std::string_view text) const;

        // One expression on one line: an argument or a variable's initial value.
        ParseResult<Expression> parseExpression(std::string_view text) const;

      private:
        const FunctionTable& functionTable;
    };
}
