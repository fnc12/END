#pragma once

#include "model/script_line.h"
#include "storage.h"

#include <vector>

namespace end_editor::client {

    // One script's (or group's) lines, "if" first, then "then", then "else", each by clause and position, and its
    // hints. Read when it is shown.
    struct ScriptDetail {
        std::vector<ScriptLine> lines;
        std::vector<MapScriptHintRow> hints;
    };
}
