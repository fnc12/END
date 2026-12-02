#pragma once

#include "agent/model/script_line.h"

#include <vector>

namespace end_editor::agent {

    // A script's lines: its conditions as OR blocks of AND-ed conditions ("if"), its actions
    // ("then") and its false actions ("else").
    struct ScriptSections {
        std::vector<std::vector<ScriptLine>> conditionBlocks;
        std::vector<ScriptLine> actions;
        std::vector<ScriptLine> falseActions;

        bool operator==(const ScriptSections&) const = default;
    };
}
