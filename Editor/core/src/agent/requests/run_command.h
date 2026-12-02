#pragma once

#include "agent/agent_defaults.h"
#include "agent/until.h"

#include <chrono>
#include <string_view>

namespace end_editor::agent {

    // POST /command[?wait=none|work|models][&timeout=<ms>], the body one command line.
    struct RunCommand {
        std::string_view text;  // the request's body; sent before the request is dropped
        Until until = Until::work;
        std::chrono::milliseconds timeout = defaultTimeout;
    };
}
