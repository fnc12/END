#pragma once

#include "agent/connection_id.h"
#include "agent/pending_answer.h"

namespace end_editor::agent {

    // A request of a connection whose answer waits.
    struct WaitingRequest {
        ConnectionId connectionId = 0;
        PendingAnswer pendingAnswer;
    };
}
