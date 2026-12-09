#pragma once

// The few socket calls the handoff needs, the same on Windows (Winsock) and elsewhere (BSD sockets).
// A socket is an std::intptr_t, -1 for none.

#include <cstdint>

namespace end_links::loopback_sockets {

    constexpr std::intptr_t noSocket = -1;

    // WSAStartup on Windows; true elsewhere.
    bool startNetwork();

    void stopNetwork();

    // A TCP socket, or noSocket.
    std::intptr_t openStream();

    void closeSocket(std::intptr_t socket);

    bool setNonBlocking(std::intptr_t socket);

    // The last call failed only because it would have blocked.
    bool wouldBlock();

    // Binds to 127.0.0.1:<port> (0: the system picks) and listens; the port, 0 on failure.
    std::uint16_t listenOnLoopback(std::intptr_t socket);

    bool connectToLoopback(std::intptr_t socket, std::uint16_t port);

    // Received bytes for a blocking socket give up after this long.
    bool setReceiveTimeout(std::intptr_t socket, int milliseconds);

    std::intptr_t acceptClient(std::intptr_t listenSocket);

    // recv/send; the byte count, or a negative number.
    long receive(std::intptr_t socket, char* buffer, int size);

    long send(std::intptr_t socket, const char* data, int size);

}
