// The core's side of the agent server (README "Agent server"): agent.start / agent.stop, and what
// the server's router asks of the editor (agent::EditorControl). Requests, answers and their JSON
// live in agent/; commands go through send(), like the clients' (commands::parse reads them once).
#include "editor_core.h"

#include "agent/base64_encoder.h"
#include "cameos/model_cameo_reader.h"
#include "end_model/cameo_renderer.h"
#include "end_model/image_encoder.h"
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

    std::vector<std::string> EditorCore::mapCameoNames() const {
        const auto iniText = this->layer.iniText();
        return iniText ? ModelCameoReader().imageNames(*iniText) : std::vector<std::string>{};
    }

    std::optional<agent::MapCameo> EditorCore::mapCameo(std::string_view imageName, std::string& error) const {
        const auto iniText = this->layer.iniText();
        if (!iniText) {
            error = "the open map has no map.ini (or no map is open)";
            return std::nullopt;
        }
        const auto cameoRequest = ModelCameoReader().read(*iniText, imageName, error);
        if (!cameoRequest) {
            return std::nullopt;
        }
        const auto cameoPicture = end_model::CameoRenderer(this->files).render(*cameoRequest);
        agent::MapCameo mapCameo;
        mapCameo.image = std::string(imageName);
        mapCameo.width = cameoPicture.image.width;
        mapCameo.height = cameoPicture.image.height;
        mapCameo.modelPixels = cameoPicture.modelPixels;
        for (const auto& cameoModel: cameoRequest->cameoModels) {
            mapCameo.models.push_back(cameoModel.name);
        }
        mapCameo.warnings = cameoPicture.warnings;
        mapCameo.pngBase64 = agent::Base64Encoder().encode(end_model::ImageEncoder().png(cameoPicture.image));
        return mapCameo;
    }
}
