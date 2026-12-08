#pragma once

#include <map>
#include <string>

namespace end_online {

    // The first line of an HTTP request the browser sent to the game's loopback listener.
    struct LoopbackRequest {
        std::string method;
        std::string path;
        std::map<std::string, std::string> query;
    };

}
