#pragma once

#include <map>
#include <string>
#include <vector>

namespace end_links {

    // How this run of the game was started: its arguments (without the program, UTF-8) and the launcher's
    // variables among MapLinkStartCommand::environmentVariables() (only the ones that are set and not empty).
    struct GameStart {
        std::vector<std::string> arguments;

        std::map<std::string, std::string> environment;

        bool operator==(const GameStart&) const = default;
    };

}
