#include "agent/agent_service.h"

#include "overloaded.h"

#include <chrono>
#include <utility>

namespace end_editor::agent {

    AgentService::AgentService(std::uint16_t port, EditorControl& editorControl, Storage& storage) :
        agentServer(port), storeStateReader(storage), storeMapReader(storage), storeCatalogReader(storage),
        storeScriptReader(storage), storeTriggerReader(storage), agentRouter(editorControl,
                                                                             this->storeStateReader,
                                                                             this->storeMapReader,
                                                                             this->storeCatalogReader,
                                                                             this->storeScriptReader,
                                                                             this->storeTriggerReader) {}

    std::uint16_t AgentService::port() const {
        return this->agentServer.port();
    }

    void AgentService::serve() {
        this->agentServer.poll();
        // An answer can let the next pipelined request of its connection in: read until none is left.
        while (const auto httpRequest = this->agentServer.next()) {
            this->handle(*httpRequest);
        }
    }

    void AgentService::handle(const HttpRequest& httpRequest) {
        const auto parsed = this->requestParser.parse(httpRequest.method, httpRequest.target, httpRequest.body);
        if (const auto* refusal = std::get_if<Refusal>(&parsed)) {
            this->send(httpRequest.connectionId, this->agentRouter.refuse(*refusal));
            return;
        }
        auto routeOutcome = this->agentRouter.route(std::get<Request>(parsed), std::chrono::steady_clock::now());
        std::visit(Overloaded{[this, &httpRequest](const Reply& reply) {
                                  this->send(httpRequest.connectionId, reply);
                              },
                              [this, &httpRequest](PendingAnswer& pendingAnswer) {
                                  this->waitingRequests.push_back(
                                      WaitingRequest{httpRequest.connectionId, std::move(pendingAnswer)});
                              }},
                   routeOutcome);
    }

    void AgentService::answer() {
        if (this->waitingRequests.empty()) {
            return;
        }
        const auto now = std::chrono::steady_clock::now();
        auto waiting = this->waitingRequests.begin();
        while (waiting != this->waitingRequests.end()) {
            if (!this->agentServer.connected(waiting->connectionId)) {
                waiting = this->waitingRequests.erase(waiting);  // the client gave up
                continue;
            }
            const auto reply = this->agentRouter.answer(waiting->pendingAnswer, now);
            if (!reply) {
                ++waiting;
                continue;
            }
            const auto connectionId = waiting->connectionId;
            waiting = this->waitingRequests.erase(waiting);
            this->send(connectionId, *reply);
        }
    }

    void AgentService::send(ConnectionId connectionId, const Reply& reply) {
        this->agentServer.reply(connectionId, reply.status, reply.body);
    }
}
