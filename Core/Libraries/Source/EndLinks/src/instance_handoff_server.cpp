#include "end_links/instance_handoff_server.h"

#include "end_links/instance_handoff_protocol.h"
#include "loopback_sockets.h"

#include <array>
#include <chrono>
#include <fstream>
#include <system_error>

namespace end_links {

    namespace {

        constexpr std::size_t maximumClients = 8;

        constexpr std::int64_t clientTimeoutMilliseconds = 5000;

        std::int64_t nowMilliseconds() {
            const auto now = std::chrono::steady_clock::now().time_since_epoch();
            return std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
        }

        std::string portFileText(std::uint16_t port) {
            return std::to_string(port) + "\n";
        }

    }

    InstanceHandoffServer::InstanceHandoffServer() = default;

    InstanceHandoffServer::~InstanceHandoffServer() {
        this->close();
    }

    bool InstanceHandoffServer::open(const std::filesystem::path& portFilePath) {
        this->close();
#if defined(_WIN32)
        if (!loopback_sockets::startNetwork()) {
            return false;
        }
        this->networkStarted = true;
#endif
        const std::intptr_t socket = loopback_sockets::openStream();
        if (socket == loopback_sockets::noSocket) {
            this->close();
            return false;
        }
        const std::uint16_t port = loopback_sockets::listenOnLoopback(socket);
        if (port == 0 || !loopback_sockets::setNonBlocking(socket)) {
            loopback_sockets::closeSocket(socket);
            this->close();
            return false;
        }
        this->listenSocket = socket;
        this->listenPort = port;
        std::error_code error;
        std::filesystem::create_directories(portFilePath.parent_path(), error);
        std::ofstream stream(portFilePath, std::ios::binary | std::ios::trunc);
        stream << portFileText(port);
        stream.close();
        if (!stream) {
            this->close();
            return false;
        }
        this->portFile = portFilePath;
        return true;
    }

    std::uint16_t InstanceHandoffServer::port() const {
        return this->listenPort;
    }

    std::vector<std::string> InstanceHandoffServer::poll() {
        std::vector<std::string> links;
        if (this->listenSocket == loopback_sockets::noSocket) {
            return links;
        }
        const std::int64_t now = nowMilliseconds();
        while (this->clients.size() < maximumClients) {
            const std::intptr_t accepted = loopback_sockets::acceptClient(this->listenSocket);
            if (accepted == loopback_sockets::noSocket) {
                break;
            }
            if (!loopback_sockets::setNonBlocking(accepted)) {
                loopback_sockets::closeSocket(accepted);
                continue;
            }
            this->clients.push_back(Client{accepted, {}, now + clientTimeoutMilliseconds});
        }
        for (Client& client: this->clients) {
            std::array<char, 512> buffer{};
            while (client.socket != loopback_sockets::noSocket) {
                const long received = loopback_sockets::receive(client.socket, buffer.data(), int(buffer.size()));
                if (received > 0) {
                    client.request.append(buffer.data(), std::size_t(received));
                    if (client.request.size() > InstanceHandoffProtocol::maximumRequestSize) {
                        this->closeClient(client);
                    }
                    continue;
                }
                if (received < 0 && loopback_sockets::wouldBlock()) {
                    break;
                }
                this->closeClient(client);
            }
            if (client.socket == loopback_sockets::noSocket) {
                continue;
            }
            const std::size_t lineEnd = client.request.find('\n');
            if (lineEnd != std::string::npos) {
                const std::string_view line = std::string_view(client.request).substr(0, lineEnd);
                if (line.starts_with(InstanceHandoffProtocol::requestPrefix)) {
                    links.emplace_back(line.substr(InstanceHandoffProtocol::requestPrefix.size()));
                    const std::string_view answer = InstanceHandoffProtocol::answer;
                    loopback_sockets::send(client.socket, answer.data(), int(answer.size()));
                }
                this->closeClient(client);
            } else if (now > client.deadlineMilliseconds) {
                this->closeClient(client);
            }
        }
        std::erase_if(this->clients, [](const Client& client) { return client.socket == loopback_sockets::noSocket; });
        return links;
    }

    void InstanceHandoffServer::close() {
        for (Client& client: this->clients) {
            this->closeClient(client);
        }
        this->clients.clear();
        if (this->listenSocket != loopback_sockets::noSocket) {
            loopback_sockets::closeSocket(this->listenSocket);
            this->listenSocket = loopback_sockets::noSocket;
        }
        if (!this->portFile.empty()) {
            // Another start of the game may have written its own port since; that file stays.
            std::ifstream stream(this->portFile, std::ios::binary);
            std::string text((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
            stream.close();
            if (text == portFileText(this->listenPort)) {
                std::error_code error;
                std::filesystem::remove(this->portFile, error);
            }
            this->portFile.clear();
        }
        this->listenPort = 0;
#if defined(_WIN32)
        if (this->networkStarted) {
            loopback_sockets::stopNetwork();
            this->networkStarted = false;
        }
#endif
    }

    void InstanceHandoffServer::closeClient(Client& client) {
        loopback_sockets::closeSocket(client.socket);
        client.socket = loopback_sockets::noSocket;
    }

}
