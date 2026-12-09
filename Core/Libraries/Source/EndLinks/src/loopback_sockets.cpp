#include "loopback_sockets.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#endif

namespace end_links::loopback_sockets {

    namespace {

#if defined(MSG_NOSIGNAL)
        // A peer that closed its end must not kill the game with SIGPIPE (Linux).
        constexpr int sendFlags = MSG_NOSIGNAL;
#else
        constexpr int sendFlags = 0;
#endif

#if defined(_WIN32)
        using NativeSocket = SOCKET;
#else
        using NativeSocket = int;
#endif

        NativeSocket native(std::intptr_t socket) {
            return static_cast<NativeSocket>(socket);
        }

        std::intptr_t fromNative(NativeSocket socket) {
#if defined(_WIN32)
            return socket == INVALID_SOCKET ? noSocket : static_cast<std::intptr_t>(socket);
#else
            return socket < 0 ? noSocket : static_cast<std::intptr_t>(socket);
#endif
        }

        sockaddr_in loopbackAddress(std::uint16_t port) {
            sockaddr_in address{};
            address.sin_family = AF_INET;
            address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            address.sin_port = htons(port);
            return address;
        }

        void keepFromSignals(std::intptr_t socket) {
#if defined(SO_NOSIGPIPE)
            // macOS has no MSG_NOSIGNAL: the socket itself is told not to raise SIGPIPE.
            int noSignal = 1;
            setsockopt(native(socket), SOL_SOCKET, SO_NOSIGPIPE, &noSignal, sizeof(noSignal));
#else
            (void)socket;
#endif
        }

    }

    bool startNetwork() {
#if defined(_WIN32)
        WSADATA data{};
        return WSAStartup(MAKEWORD(2, 2), &data) == 0;
#else
        return true;
#endif
    }

    void stopNetwork() {
#if defined(_WIN32)
        WSACleanup();
#endif
    }

    std::intptr_t openStream() {
        const std::intptr_t socket = fromNative(::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
        if (socket != noSocket) {
            keepFromSignals(socket);
        }
        return socket;
    }

    void closeSocket(std::intptr_t socket) {
        if (socket == noSocket) {
            return;
        }
#if defined(_WIN32)
        closesocket(native(socket));
#else
        ::close(native(socket));
#endif
    }

    bool setNonBlocking(std::intptr_t socket) {
#if defined(_WIN32)
        u_long nonBlocking = 1;
        return ioctlsocket(native(socket), FIONBIO, &nonBlocking) == 0;
#else
        const int flags = fcntl(native(socket), F_GETFL, 0);
        return flags >= 0 && fcntl(native(socket), F_SETFL, flags | O_NONBLOCK) == 0;
#endif
    }

    bool wouldBlock() {
#if defined(_WIN32)
        return WSAGetLastError() == WSAEWOULDBLOCK;
#else
        return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;
#endif
    }

    std::uint16_t listenOnLoopback(std::intptr_t socket) {
        sockaddr_in address = loopbackAddress(0);
        socklen_t length = sizeof(address);
        if (::bind(native(socket), reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0 ||
            ::listen(native(socket), 8) != 0 ||
            ::getsockname(native(socket), reinterpret_cast<sockaddr*>(&address), &length) != 0) {
            return 0;
        }
        return ntohs(address.sin_port);
    }

    bool connectToLoopback(std::intptr_t socket, std::uint16_t port) {
        sockaddr_in address = loopbackAddress(port);
        return ::connect(native(socket), reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0;
    }

    bool setReceiveTimeout(std::intptr_t socket, int milliseconds) {
#if defined(_WIN32)
        const DWORD timeout = DWORD(milliseconds);
        return setsockopt(native(socket), SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout),
                          sizeof(timeout)) == 0;
#else
        timeval timeout{};
        timeout.tv_sec = milliseconds / 1000;
        timeout.tv_usec = (milliseconds % 1000) * 1000;
        return setsockopt(native(socket), SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0;
#endif
    }

    std::intptr_t acceptClient(std::intptr_t listenSocket) {
        const std::intptr_t socket = fromNative(::accept(native(listenSocket), nullptr, nullptr));
        if (socket != noSocket) {
            keepFromSignals(socket);
        }
        return socket;
    }

    long receive(std::intptr_t socket, char* buffer, int size) {
        return long(::recv(native(socket), buffer, size, 0));
    }

    long send(std::intptr_t socket, const char* data, int size) {
        return long(::send(native(socket), data, size, sendFlags));
    }

}
