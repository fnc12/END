#pragma once

#include <string>

namespace end_online {

    // PKCE (RFC 7636, S256): the game keeps the verifier and sends the challenge with the login.
    struct PkcePair {
        std::string verifier;
        std::string challenge;
    };

}
