#pragma once

#include "agent/pending_answer.h"
#include "agent/reply.h"

#include <variant>

namespace end_editor::agent {

    // What the router makes of a request: an answer now, or one that waits for the editor's work.
    using RouteOutcome = std::variant<Reply, PendingAnswer>;
}
