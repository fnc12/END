#pragma once

#include <string>

namespace end_online {

    // The relay's answer to a ping, with the ping's token.
    struct RelayPong {
        std::string token;

        bool operator==(const RelayPong&) const = default;
    };

}
