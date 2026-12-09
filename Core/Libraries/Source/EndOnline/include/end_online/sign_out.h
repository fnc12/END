#pragma once

#include <filesystem>
#include <string_view>
#include <thread>

namespace end_online {

    // Signs the player out of a server: the stored refresh token is forgotten at once (the next Online
    // Lobby asks how to sign in), and the server is asked to end that session (POST /auth/logout) on a
    // thread of its own, 5 seconds at most, so the menu never waits. The destructor waits for it.
    class SignOut {
      public:
        SignOut() = default;

        ~SignOut();

        SignOut(const SignOut&) = delete;

        SignOut& operator=(const SignOut&) = delete;

        // False when there was no stored sign-in for this server.
        bool signOut(std::string_view relayUrl, const std::filesystem::path& storePath);

      private:
        std::thread worker;
    };

}
