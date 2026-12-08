#pragma once

#include "end_online/pkce_pair.h"

#include <string>
#include <string_view>

namespace end_online {

    class PkceGenerator {
      public:
        // A new pair from 32 random bytes (the verifier is 43 base64url characters).
        PkcePair make() const;

        // The pair of these random bytes (tests).
        PkcePair fromRandomBytes(std::string_view randomBytes) const;

        // base64url(SHA-256(verifier)).
        std::string challengeOf(std::string_view verifier) const;
    };

}
