#include "end_online/loopback_listener.h"

#include "end_online/loopback_request_parser.h"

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
#include <unistd.h>
#endif

#include <algorithm>
#include <array>

namespace end_online {

    namespace {

        constexpr std::size_t maximumClients = 16;
        constexpr std::size_t maximumRequestSize = 8192;
        constexpr std::chrono::seconds clientTimeout{10};
        constexpr std::intptr_t noSocket = -1;
#if defined(MSG_NOSIGNAL)
        // A browser that closed its end must not kill the game with SIGPIPE (Linux).
        constexpr int sendFlags = MSG_NOSIGNAL;
#else
        constexpr int sendFlags = 0;
#endif

#if defined(_WIN32)
        using NativeSocket = SOCKET;

        NativeSocket native(std::intptr_t socket) {
            return static_cast<NativeSocket>(socket);
        }

        void closeSocket(std::intptr_t socket) {
            closesocket(native(socket));
        }

        bool setNonBlocking(std::intptr_t socket) {
            u_long nonBlocking = 1;
            return ioctlsocket(native(socket), FIONBIO, &nonBlocking) == 0;
        }

        bool wouldBlock() {
            return WSAGetLastError() == WSAEWOULDBLOCK;
        }

        std::intptr_t fromNative(NativeSocket socket) {
            return socket == INVALID_SOCKET ? noSocket : static_cast<std::intptr_t>(socket);
        }
#else
        using NativeSocket = int;

        NativeSocket native(std::intptr_t socket) {
            return static_cast<NativeSocket>(socket);
        }

        void closeSocket(std::intptr_t socket) {
            ::close(native(socket));
        }

        bool setNonBlocking(std::intptr_t socket) {
            const int flags = fcntl(native(socket), F_GETFL, 0);
            return flags >= 0 && fcntl(native(socket), F_SETFL, flags | O_NONBLOCK) == 0;
        }

        bool wouldBlock() {
            return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;
        }

        std::intptr_t fromNative(NativeSocket socket) {
            return socket < 0 ? noSocket : static_cast<std::intptr_t>(socket);
        }
#endif

        std::string page(std::string_view status, std::string_view title, std::string_view text) {
            const std::string body = "<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\"><title>END</title>"
                                     "<style>body{font:16px/1.5 system-ui,sans-serif;margin:15vh auto;max-width:28em;"
                                     "padding:0 16px;text-align:center}</style></head><body><h1>" +
                                     std::string(title) + "</h1><p>" + std::string(text) + "</p></body></html>";
            return "HTTP/1.1 " + std::string(status) +
                   "\r\nContent-Type: text/html; charset=utf-8\r\nCache-Control: no-store\r\nConnection: close\r\n"
                   "Content-Length: " +
                   std::to_string(body.size()) + "\r\n\r\n" + body;
        }

    }

    LoopbackListener::LoopbackListener() = default;

    LoopbackListener::~LoopbackListener() {
        this->close();
    }

    bool LoopbackListener::open() {
        this->close();
#if defined(_WIN32)
        WSADATA data{};
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
            this->failure = "The network could not start.";
            return false;
        }
        this->networkStarted = true;
#endif
        const std::intptr_t socket = fromNative(::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
        if (socket == noSocket) {
            this->failure = "The game could not open a local port for the sign-in.";
            return false;
        }
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = 0;
        socklen_t length = sizeof(address);
        if (::bind(native(socket), reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0 ||
            ::listen(native(socket), 8) != 0 || !setNonBlocking(socket) ||
            ::getsockname(native(socket), reinterpret_cast<sockaddr*>(&address), &length) != 0) {
            closeSocket(socket);
            this->failure = "The game could not open a local port for the sign-in.";
            return false;
        }
        this->listenSocket = socket;
        this->listenPort = ntohs(address.sin_port);
        this->failure.clear();
        return true;
    }

    std::uint16_t LoopbackListener::port() const {
        return this->listenPort;
    }

    std::string LoopbackListener::redirectUri() const {
        return "http://127.0.0.1:" + std::to_string(this->listenPort) + "/callback";
    }

    std::optional<LoopbackCallback> LoopbackListener::poll(std::string_view expectedState) {
        if (this->listenSocket == noSocket) {
            return std::nullopt;
        }
        const auto now = std::chrono::steady_clock::now();
        while (this->clients.size() < maximumClients) {
            const std::intptr_t accepted = fromNative(::accept(native(this->listenSocket), nullptr, nullptr));
            if (accepted == noSocket) {
                break;
            }
#if defined(SO_NOSIGPIPE)
            // macOS has no MSG_NOSIGNAL: the socket itself is told not to raise SIGPIPE.
            int noSignal = 1;
            setsockopt(native(accepted), SOL_SOCKET, SO_NOSIGPIPE, &noSignal, sizeof(noSignal));
#endif
            if (!setNonBlocking(accepted)) {
                closeSocket(accepted);
                continue;
            }
            this->clients.push_back(Client{accepted, {}, now + clientTimeout});
        }
        std::optional<LoopbackCallback> callback;
        for (Client& client : this->clients) {
            std::array<char, 2048> buffer{};
            while (client.socket != noSocket) {
                const auto received = ::recv(native(client.socket), buffer.data(), static_cast<int>(buffer.size()), 0);
                if (received > 0) {
                    client.request.append(buffer.data(), static_cast<std::size_t>(received));
                    if (client.request.size() > maximumRequestSize) {
                        this->closeClient(client);
                    }
                    continue;
                }
                if (received < 0 && wouldBlock()) {
                    break;
                }
                this->closeClient(client);
            }
            if (client.socket == noSocket) {
                continue;
            }
            const std::size_t headEnd = client.request.find("\r\n\r\n");
            if (headEnd != std::string::npos) {
                const std::string response = this->answer(std::string_view(client.request).substr(0, headEnd),
                                                          expectedState, callback);
                // A small answer fits the socket's buffer; whatever does not is not worth waiting for.
                ::send(native(client.socket), response.data(), static_cast<int>(response.size()), sendFlags);
                this->closeClient(client);
            } else if (now > client.deadline) {
                this->closeClient(client);
            }
        }
        std::erase_if(this->clients, [](const Client& client) { return client.socket == noSocket; });
        return callback;
    }

    std::string LoopbackListener::answer(std::string_view requestHead, std::string_view expectedState,
                                         std::optional<LoopbackCallback>& callback) const {
        const auto request = LoopbackRequestParser().parse(requestHead);
        if (!request || request->method != "GET" || request->path != "/callback") {
            return page("404 Not Found", "Not found", "This address only takes the END sign-in.");
        }
        const auto state = request->query.find("state");
        const auto code = request->query.find("code");
        if (state == request->query.end() || state->second != expectedState || code == request->query.end() ||
            code->second.empty() || callback.has_value()) {
            return page("400 Bad Request", "Sign-in not finished",
                        "This answer is not for the sign-in the game is waiting for. Start it again from the game.");
        }
        callback = LoopbackCallback{code->second};
        return page("200 OK", "Signed in", "You can close this tab and go back to END.");
    }

    void LoopbackListener::closeClient(Client& client) {
        if (client.socket != noSocket) {
            closeSocket(client.socket);
            client.socket = noSocket;
        }
    }

    void LoopbackListener::close() {
        for (Client& client : this->clients) {
            this->closeClient(client);
        }
        this->clients.clear();
        if (this->listenSocket != noSocket) {
            closeSocket(this->listenSocket);
            this->listenSocket = noSocket;
        }
        this->listenPort = 0;
#if defined(_WIN32)
        if (this->networkStarted) {
            WSACleanup();
            this->networkStarted = false;
        }
#endif
    }

    const std::string& LoopbackListener::failureText() const {
        return this->failure;
    }

}
