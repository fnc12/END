#pragma once

#include "line_path.h"
#include "trigger_line.h"

#include "end_triggers/trigger.h"

#include <string>
#include <variant>

namespace end_editor {

    // A line of a trigger at a path: taken out, put in (a line of the kind the section takes) or
    // looked at in place. Errors are the note the user sees.
    class TriggerLines {
      public:
        // A pointer to the line in its list: valid until the trigger's lists change.
        using LineNode = std::variant<etg::Event*, etg::Condition*, etg::Action*, etg::Comment*>;

        // Removes the line (an if with its blocks).
        std::variant<TriggerLine, std::string> take(etg::Trigger& trigger, const LinePath& linePath) const;

        // Inserts it before the line at the path, or at the end of the list when the index is its
        // size. "" when done.
        std::string put(etg::Trigger& trigger, const LinePath& linePath, TriggerLine&& triggerLine) const;

        std::variant<LineNode, std::string> find(etg::Trigger& trigger, const LinePath& linePath) const;

        // Whether the path's list exists and has room for an insertion at its index.
        std::string checkInsertion(etg::Trigger& trigger, const LinePath& linePath) const;
    };
}
