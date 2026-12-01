#pragma once

#include "action.h"
#include "comment.h"
#include "condition.h"
#include "event.h"

#include <string>
#include <variant>
#include <vector>

namespace etg {

    // A trigger: when (events), if (conditions), what (actions). Comments stay where they were
    // written: the comments at the start of its body are the trigger's own (WC3's trigger comment),
    // the others are lines of its blocks.
    struct Trigger {
        std::string name;
        std::string categoryName;  // "": none
        bool enabled = true;  // WC3 "Enabled": compiled at all
        bool initiallyOn = true;  // WC3 "Initially On": the process starts with it on
        std::vector<Comment> comments;
        std::vector<std::variant<Event, Comment>> events;
        std::vector<std::variant<Condition, Comment>> conditions;
        std::vector<Action> actions;

        bool operator==(const Trigger&) const = default;
    };
}
