#pragma once

#include "agent/command_marks.h"
#include "agent/until.h"

#include <chrono>
#include <optional>

namespace end_editor::agent {

    // A command or a wait whose answer comes once its work is done or its time is up (the router
    // is asked again after each update's work). A command's marks say what it changed.
    struct PendingAnswer {
        Until until = Until::work;
        std::chrono::steady_clock::time_point deadline;
        std::optional<CommandMarks> commandMarks;  // POST /command; none for GET /wait

        bool operator==(const PendingAnswer&) const = default;
    };
}
