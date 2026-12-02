#pragma once

#include "agent/agent_defaults.h"
#include "agent/until.h"

#include <chrono>

namespace end_editor::agent {

    // GET /wait[?until=work|models][&timeout=<ms>]: the state once the work is done.
    struct Wait {
        Until until = Until::work;
        std::chrono::milliseconds timeout = defaultTimeout;
    };
}
