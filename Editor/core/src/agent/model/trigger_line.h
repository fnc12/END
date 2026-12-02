#pragma once

#include "agent/model/trigger_part.h"

#include <string>
#include <vector>

namespace end_editor::agent {

    // A row of a trigger's right side (a section header or a line) with its phrase's parts.
    struct TriggerLine {
        std::string kind;
        std::string section;
        std::string path;
        int depth = 0;
        bool enabled = true;
        std::string text;
        std::string phrase;
        std::string error;
        std::vector<TriggerPart> triggerParts;

        bool operator==(const TriggerLine&) const = default;
    };
}
