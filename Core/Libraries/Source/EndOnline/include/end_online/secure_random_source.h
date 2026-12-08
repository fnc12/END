#pragma once

#include <cstddef>
#include <string>

namespace end_online {

    // Random bytes for the sign-in's PKCE verifier and state: std::random_device, which takes them from
    // the operating system on every platform the game is built for (MSVC: RtlGenRandom; libc++ and
    // libstdc++: arc4random, getrandom or /dev/urandom).
    class SecureRandomSource {
      public:
        std::string bytes(std::size_t count) const;
    };

}
