#pragma once

#include "end_online/loopback_callback.h"

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace end_online {

    // The game's side of the browser sign-in's return (RFC 8252 loopback redirect): a TCP listener on
    // 127.0.0.1 at a port the system picks, never blocking. poll() accepts and answers whatever the
    // browser sent; GET /callback with the expected state and a code ends it (the browser gets a
    // "go back to the game" page). A callback with another state (not our request) is answered and
    // ignored. Only 127.0.0.1: nothing outside this computer can reach it.
    class LoopbackListener {
      public:
        LoopbackListener();

        ~LoopbackListener();

        LoopbackListener(const LoopbackListener&) = delete;

        LoopbackListener& operator=(const LoopbackListener&) = delete;

        // Starts listening; false when the system refuses (the text says why: failureText()).
        bool open();

        std::uint16_t port() const;

        // "http://127.0.0.1:<port>/callback".
        std::string redirectUri() const;

        // Answers waiting requests; the code once a callback of `expectedState` arrived.
        std::optional<LoopbackCallback> poll(std::string_view expectedState);

        void close();

        const std::string& failureText() const;

      private:
        struct Client {
            std::intptr_t socket = -1;
            std::string request;
            std::chrono::steady_clock::time_point deadline;
        };

        // The answer to one complete request head; sets `callback` when it is the one awaited.
        std::string answer(std::string_view requestHead, std::string_view expectedState,
                           std::optional<LoopbackCallback>& callback) const;

        void closeClient(Client& client);

        std::intptr_t listenSocket = -1;
        std::uint16_t listenPort = 0;
        std::vector<Client> clients;
        std::string failure;
#if defined(_WIN32)
        bool networkStarted = false;
#endif
    };

}
