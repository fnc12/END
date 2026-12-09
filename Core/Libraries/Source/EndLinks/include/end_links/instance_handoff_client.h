#pragma once

#include <filesystem>
#include <string_view>

namespace end_links {

    // A starting game's side of the single-instance handoff (InstanceHandoffServer): gives the link
    // to the game that is already running. True only when that game answered "END-OK"; then this
    // start quits. False when there is no port file, nothing listens there, or what listens is not
    // the game (a port reused by another program never gets the link as an answer).
    class InstanceHandoffClient {
      public:
        bool send(const std::filesystem::path& portFilePath, std::string_view link) const;
    };

}
