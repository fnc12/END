#pragma once

#include "agent/model/trigger_line.h"
#include "agent/model/trigger_line_error.h"

#include <string>
#include <vector>

namespace end_editor::agent {

    // GET /map/triggers/<name>: one trigger's text, its lines with paths, phrases and parts, its
    // errors.
    struct TriggerDetail {
        std::string name;
        std::string category;
        bool enabled = true;
        bool initiallyOn = true;
        std::string comment;
        std::string text;
        int errors = 0;
        std::vector<TriggerLine> triggerLines;
        std::vector<TriggerLineError> triggerLineErrors;

        bool operator==(const TriggerDetail&) const = default;
    };
}
