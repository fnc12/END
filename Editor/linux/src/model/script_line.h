#pragma once

#include "storage.h"

#include <vector>

namespace end_editor::client {

    // A condition or an action of a script with the parts of its sentence (the template's text and the parameters).
    struct ScriptLine {
        MapScriptLineRow mapScriptLineRow;
        std::vector<MapScriptPartRow> parts;
    };
}
