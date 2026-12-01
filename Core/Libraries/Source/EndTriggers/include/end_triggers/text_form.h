#pragma once

// The text form (END-TRIGGERS-DESIGN.md, 6): how a trigger is stored in the map file, what the
// editor's agent server reads and writes, and what reviewers read. Text is parsed once, at the
// boundary, into the typed tree (model.h); the first error stops the parse and says where. The
// printer is canonical (two spaces per level, one line per event, condition and action, minimal
// parentheses), so print(parse(text)) == text for canonical text and parse(print(tree)) == tree for
// any tree whose texts and names the form can carry (comments without line breaks, names that
// are identifiers).

#include "errors.h"
#include "function_table.h"
#include "model.h"

#include <string>
#include <string_view>
#include <variant>

namespace etg {

    template<class T>
    using Parsed = std::variant<T, Error>;

    // A whole set: "etg 1", then categories, variables, initial values and triggers.
    Parsed<TriggerMap> parseFile(std::string_view text, const FunctionTable& table = functionTable());
    // One trigger, "trigger "Name" ... { ... }": a row of the map file.
    Parsed<Trigger> parseTrigger(std::string_view text, const FunctionTable& table = functionTable());
    // One expression on one line: an argument or a variable's initial value.
    Parsed<Expression> parseExpression(std::string_view text, const FunctionTable& table = functionTable());

    // The printers append to out.
    void print(const TriggerMap& map, std::string& out, const FunctionTable& table = functionTable());
    void print(const Trigger& trigger, std::string& out, const FunctionTable& table = functionTable());
    void print(const Expression& expression, std::string& out, const FunctionTable& table = functionTable());

    template<class T>
    std::string toText(const T& value, const FunctionTable& table = functionTable()) {
        std::string out;
        print(value, out, table);
        return out;
    }

    // The words the text form reserves; no variable can have these names.
    bool isKeyword(std::string_view word);
    // Whether a name can be a variable's: an identifier ([A-Za-z_][A-Za-z0-9_]*) and no keyword.
    bool isVariableName(std::string_view name);
}
