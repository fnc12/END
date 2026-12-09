#include "end_links/instance_handoff_client.h"

#include "end_links/instance_handoff_protocol.h"
#include "loopback_sockets.h"

#include <array>
#include <charconv>
#include <fstream>
#include <string>

namespace end_links {

    namespace {

        constexpr int answerTimeoutMilliseconds = 3000;

        std::uint16_t portIn(const std::filesystem::path& portFilePath) {
            std::ifstream stream(portFilePath, std::ios::binary);
            std::array<char, 16> text{};
            stream.read(text.data(), std::streamsize(text.size() - 1));
            const std::size_t length = std::size_t(stream.gcount());
            unsigned port = 0;
            const auto [end, error] = std::from_chars(text.data(), text.data() + length, port);
            if (error != std::errc() || end == text.data() || port == 0 || port > 65535) {
                return 0;
            }
            return std::uint16_t(port);
        }

    }

    bool InstanceHandoffClient::send(const std::filesystem::path& portFilePath, std::string_view link) const {
        if (link.find('\n') != std::string_view::npos || link.find('\r') != std::string_view::npos ||
            InstanceHandoffProtocol::requestPrefix.size() + link.size() + 1 > InstanceHandoffProtocol::maximumRequestSize) {
            return false;
        }
        const std::uint16_t port = portIn(portFilePath);
        if (port == 0 || !loopback_sockets::startNetwork()) {
            return false;
        }
        bool answered = false;
        const std::intptr_t socket = loopback_sockets::openStream();
        if (socket != loopback_sockets::noSocket && loopback_sockets::connectToLoopback(socket, port) &&
            loopback_sockets::setReceiveTimeout(socket, answerTimeoutMilliseconds)) {
            std::string request(InstanceHandoffProtocol::requestPrefix);
            request.append(link);
            request.push_back('\n');
            if (loopback_sockets::send(socket, request.data(), int(request.size())) == long(request.size())) {
                std::string answer;
                std::array<char, 64> buffer{};
                while (answer.size() < InstanceHandoffProtocol::answer.size()) {
                    const long received = loopback_sockets::receive(socket, buffer.data(), int(buffer.size()));
                    if (received <= 0) {
                        break;
                    }
                    answer.append(buffer.data(), std::size_t(received));
                }
                answered = answer == InstanceHandoffProtocol::answer;
            }
        }
        loopback_sockets::closeSocket(socket);
        loopback_sockets::stopNetwork();
        return answered;
    }

}
