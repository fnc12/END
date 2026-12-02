// The core's side of the agent server (README "Agent server"): agent.start / agent.stop, and what
// the server's router asks of the editor (agent::EditorControl). Requests, answers and their JSON
// live in agent/; commands go through send(), like the clients' (commands::parse reads them once).
#include "editor_core.h"

#include "overloaded.h"

#include <algorithm>
#include <stdexcept>

namespace end_editor {

    std::string EditorCore::accept(commands::AgentControl&& command) {
        if (this->servingAgent) {
            return "error:agent_command";  // the agent does not turn its own server off or move it
        }
        // Waiting requests get no answer: their connections close with the server.
        this->agentService.reset();
        return std::visit(Overloaded{[this](const commands::StartAgent& start) {
                                         try {
                                             this->agentService = std::make_unique<agent::AgentService>(start.port,
                                                                                                        *this,
                                                                                                        *this->storage);
                                         } catch (const std::exception&) {
                                             return std::string("error:agent_listen");
                                         }
                                         return std::string();
                                     },
                                     [](const commands::StopAgent&) {
                                         return std::string();
                                     }},
                          command);
    }

    std::uint16_t EditorCore::agentPort() const {
        if (!this->agentService) {
            return 0;
        }
        return this->agentService->port();
    }

    std::size_t EditorCore::pendingJobCount() const {
        return this->jobs.size();
    }

    std::string EditorCore::runCommand(std::string_view command) {
        this->servingAgent = true;
        std::string result;
        try {
            result = this->send(command);
        } catch (const std::exception&) {
            result = "error:exception";
        }
        this->servingAgent = false;
        return result;
    }

    bool EditorCore::settled(agent::Until until) const {
        switch (until) {
            case agent::Until::none:
                return true;
            case agent::Until::work:
                // The open map's models load in the background; everything else is foreground.
                return std::all_of(this->jobs.begin(), this->jobs.end(), [](const Job& job) {
                    return std::holds_alternative<LoadMapModels>(job);
                });
            case agent::Until::models:
                return this->jobs.empty();
        }
        return true;
    }

    std::string EditorCore::triggerSetText() const {
        return this->triggers.text();
    }
}
