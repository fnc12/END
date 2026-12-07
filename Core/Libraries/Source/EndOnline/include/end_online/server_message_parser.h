#pragma once

#include "end_online/server_message.h"

#include <optional>
#include <string_view>

namespace end_online {

    // Turns one binary message from the relay into a typed value; nothing for anything malformed (a
    // wrong length, an unknown type, a payload over the limit). The server is ours, but what comes over
    // the network is checked all the same.
    class ServerMessageParser {
      public:
        std::optional<ServerMessage> parse(std::string_view frame) const;
    };

}
