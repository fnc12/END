#pragma once

#include "agent/connection_id.h"
#include "agent/method.h"

#include <string>

namespace end_editor::agent {

    // A complete HTTP request the transport (AgentServer) read from a connection.
    struct HttpRequest {
        ConnectionId connectionId = 0;
        Method method = Method::other;
        std::string target;  // "/path?query"
        std::string body;
    };
}
