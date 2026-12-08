#pragma once

#include <string>

namespace end_online {

    // What the browser brought back to the game: the one-time code of a finished sign-in.
    struct LoopbackCallback {
        std::string code;
    };

}
