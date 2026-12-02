#pragma once

namespace end_editor::agent {

    // What a script (not a group) shows in the tree: when it runs and how many lines it has.
    struct ScriptSummary {
        bool oneShot = false;
        bool easy = true;
        bool normal = true;
        bool hard = true;
        int delaySeconds = 0;
        int conditions = 0;
        int orBlocks = 0;
        int actions = 0;
        int falseActions = 0;

        bool operator==(const ScriptSummary&) const = default;
    };
}
