#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace end_links {

    // The running game's side of the single-instance handoff: a TCP listener on 127.0.0.1 at a port
    // the system picks, written to a port file in the player's folder, never blocking. A second start
    // of the game with a link (InstanceHandoffClient) gives the link here and quits. One line in,
    // one answer: "END-LINK 1 <link>\n" is answered "END-OK\n"; anything else is closed. Only
    // 127.0.0.1: nothing outside this computer can reach it; a link is checked as any other.
    class InstanceHandoffServer {
      public:
        InstanceHandoffServer();

        ~InstanceHandoffServer();

        InstanceHandoffServer(const InstanceHandoffServer&) = delete;

        InstanceHandoffServer& operator=(const InstanceHandoffServer&) = delete;

        // Listens and writes the port file; false when the system refuses.
        bool open(const std::filesystem::path& portFilePath);

        std::uint16_t port() const;

        // Answers waiting clients; the links that arrived since the last poll.
        std::vector<std::string> poll();

        // Stops listening; removes the port file when it still names this listener.
        void close();

      private:
        struct Client {
            std::intptr_t socket = -1;
            std::string request;
            std::int64_t deadlineMilliseconds = 0;
        };

        void closeClient(Client& client);

        std::intptr_t listenSocket = -1;
        std::uint16_t listenPort = 0;
        std::filesystem::path portFile;
        std::vector<Client> clients;
#if defined(_WIN32)
        bool networkStarted = false;
#endif
    };

}
