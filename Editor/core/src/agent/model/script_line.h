#pragma once

#include "agent/model/script_part.h"

#include <string>
#include <vector>

namespace end_editor::agent {

    // A condition or an action of a script, as a sentence made of parts.
    struct ScriptLine {
        int type = 0;
        std::string internalName;
        std::string templateName;
        std::string status;
        std::string note;
        std::string text;
        std::vector<ScriptPart> scriptParts;

        bool operator==(const ScriptLine&) const = default;
    };
}
