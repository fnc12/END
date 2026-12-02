#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // trigger_functions: The function table for the pickers (END-TRIGGERS-DESIGN.md 11): id, kind ("event", "call",
    // "action"), GUI category, name, phrase and hint, parameter types (comma separated), what a
    // call returns, `default_text` the call with its default arguments (what a picked function
    // starts as), the games, and `help` the "?" of an engine term (FunctionEntry::help, "" none).
    struct TriggerFunctionRow {
        std::int64_t id = 0;
        std::string functionId;
        std::string kind;
        std::string category;
        std::string name;
        std::string phrase;
        std::string hint;
        std::string help;
        std::string parameterTypes;
        std::string returnType;
        std::string defaultText;
        std::string games;
    };
}
