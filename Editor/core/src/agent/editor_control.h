#pragma once

#include "agent/model/map_cameo.h"
#include "agent/until.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace end_editor::agent {

    // What the agent server does with the editor beyond reading its store (EditorCore implements
    // it; the router's tests mock it).
    class EditorControl {
      public:
        virtual ~EditorControl() = default;

        // Sends one command line as the agent's: "" when it is accepted (done now or queued), else
        // "error:<code>". The agent's own server is not stopped or moved this way (agent.*).
        virtual std::string runCommand(std::string_view command) = 0;

        // Whether the work an answer waits for is done.
        virtual bool settled(Until until) const = 0;

        virtual std::size_t pendingJobCount() const = 0;

        // The open map's trigger set as etg text.
        virtual std::string triggerSetText() const = 0;

        // The images the open map's ModelCameo blocks define (map.ini), in file order.
        virtual std::vector<std::string> mapCameoNames() const = 0;

        // That ModelCameo block of the open map drawn from the game's models; none with `error` set (no map, no such
        // block, a field the game would refuse).
        virtual std::optional<MapCameo> mapCameo(std::string_view imageName, std::string& error) const = 0;
    };
}
