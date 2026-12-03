#pragma once

#include "agent/agent_router.h"
#include "agent/agent_server.h"
#include "agent/editor_control.h"
#include "agent/http_request.h"
#include "agent/readers/store_catalog_reader.h"
#include "agent/readers/store_map_reader.h"
#include "agent/readers/store_script_reader.h"
#include "agent/readers/store_state_reader.h"
#include "agent/readers/store_terrain_reader.h"
#include "agent/readers/store_trigger_reader.h"
#include "agent/reply.h"
#include "agent/request_parser.h"
#include "agent/waiting_request.h"
#include "storage.h"

#include <cstdint>
#include <vector>

namespace end_editor::agent {

    // The agent server as the core runs it (README "Agent server"): the HTTP transport on libhv's
    // loop (AgentServer), the request parser, the router with the store's readers, and the requests
    // whose answer waits. No thread: the core's update calls serve() first (the loop is advanced
    // once without waiting, new requests are read and answered or kept), then does its work, then
    // calls answer() for the kept ones whose work is done or whose time is up.
    class AgentService {
      public:
        // Listens on 127.0.0.1:`port` (0: a free port). Throws std::runtime_error when it cannot.
        AgentService(std::uint16_t port, EditorControl& editorControl, Storage& storage);

        std::uint16_t port() const;

        void serve();

        void answer();

      private:
        void handle(const HttpRequest& httpRequest);

        void send(ConnectionId connectionId, const Reply& reply);

        AgentServer agentServer;

        RequestParser requestParser;

        StoreStateReader storeStateReader;

        StoreMapReader storeMapReader;

        StoreCatalogReader storeCatalogReader;

        StoreScriptReader storeScriptReader;

        StoreTriggerReader storeTriggerReader;

        StoreTerrainReader storeTerrainReader;

        AgentRouter agentRouter;

        // Waiting requests get no answer when the service goes: their connections close with it.
        std::vector<WaitingRequest> waitingRequests;
    };
}
