#pragma once

#include "end_triggers/action.h"
#include "end_triggers/comment.h"
#include "end_triggers/condition.h"
#include "end_triggers/event.h"

#include <variant>

namespace end_editor {

    // One line of a trigger as a command gives it: an event, a condition, an action (never a
    // comment: that is its own alternative) or a comment, for any section.
    struct TriggerLine {
        std::variant<etg::Event, etg::Condition, etg::Action, etg::Comment> node;
    };
}
