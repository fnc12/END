#include "end_triggers/keywords.h"

#include "characters.h"

#include <algorithm>
#include <array>

namespace etg {

    namespace {
        constexpr std::array<std::string_view, 22> keywords{
            "etg",        "category", "variable", "initial", "trigger", "disabled", "initially_off", "events",
            "conditions", "actions",  "set",      "if",      "else",    "true",     "false",         "and",
            "or",         "not",      "for",      "each",    "wait",    "while",
        };
    }

    bool isKeyword(std::string_view word) {
        return std::find(keywords.begin(), keywords.end(), word) != keywords.end();
    }

    bool isVariableName(std::string_view name) {
        if (name.empty() || !isNameStart(name.front()) || isKeyword(name)) {
            return false;
        }
        return std::all_of(name.begin(), name.end(), isNameCharacter);
    }
}
