#pragma once

#include <string_view>

namespace etg {

    // Whether the word is reserved by the text form; no variable can have it as its name.
    bool isKeyword(std::string_view word);

    // Whether a name can be a variable's: an identifier ([A-Za-z_][A-Za-z0-9_]*) and no keyword.
    bool isVariableName(std::string_view name);
}
