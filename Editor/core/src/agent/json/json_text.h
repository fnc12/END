#pragma once

#include "agent/json/json.h"

#include <string>

namespace end_editor::agent {

    // The text of a JSON value as the server sends it: compact, UTF-8 as it is, a byte that is not
    // part of valid UTF-8 replaced by U+FFFD (so the text is always valid JSON, never an exception).
    std::string jsonText(const Json& json);
}
