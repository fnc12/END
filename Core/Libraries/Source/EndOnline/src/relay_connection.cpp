#include "end_online/relay_connection.h"

#include "curl_defaults.h"
#include "end_online/relay_protocol_version.h"

#include <curl/curl.h>

#include <array>
#include <cstring>
#include <utility>
#include <variant>

namespace end_online {

    namespace {

        constexpr std::size_t outboxLimit = 4 * 1024 * 1024;
        constexpr std::size_t inboxLimit = 8 * 1024 * 1024;
        constexpr std::size_t inboxDatagramLimit = 16384;
        constexpr std::chrono::seconds welcomeTimeout{15};
        constexpr std::chrono::seconds pingInterval{5};
        // Messages read per update at most, so one update never runs long.
        constexpr int messagesPerUpdate = 4096;

        CURL* easy(void* handle) {
            return static_cast<CURL*>(handle);
        }

        CURLM* multi(void* handle) {
            return static_cast<CURLM*>(handle);
        }

        std::string pingToken(std::chrono::steady_clock::time_point now) {
            const auto microseconds =
                std::chrono::duration_cast<std::chrono::microseconds>(now.time_since_epoch()).count();
            std::string token(8, '\0');
            for (int index = 0; index < 8; ++index) {
                token.at(static_cast<std::size_t>(index)) =
                    static_cast<char>((static_cast<std::uint64_t>(microseconds) >> (56 - 8 * index)) & 0xFF);
            }
            return token;
        }

        std::optional<std::chrono::steady_clock::time_point> pingTime(std::string_view token) {
            if (token.size() != 8) {
                return std::nullopt;
            }
            std::uint64_t microseconds = 0;
            for (const char byte : token) {
                microseconds = (microseconds << 8) | static_cast<std::uint8_t>(byte);
            }
            return std::chrono::steady_clock::time_point(std::chrono::microseconds(microseconds));
        }

    }

    RelayConnection::RelayConnection() = default;

    RelayConnection::~RelayConnection() {
        this->releaseHandles();
    }

    void RelayConnection::connect(std::string_view url, ClientHello clientHello) {
        this->close();
        this->clientHello = std::move(clientHello);
        CURL* handle = curl_easy_init();
        CURLM* multiHandle = curl_multi_init();
        if (handle == nullptr || multiHandle == nullptr) {
            if (handle != nullptr) {
                curl_easy_cleanup(handle);
            }
            if (multiHandle != nullptr) {
                curl_multi_cleanup(multiHandle);
            }
            this->fail("The network library could not start.");
            return;
        }
        this->easyHandle = handle;
        this->multiHandle = multiHandle;
        const std::string address(url);
        curl_easy_setopt(handle, CURLOPT_URL, address.c_str());
        // 2: connect and upgrade to a WebSocket, then hand the connection to curl_ws_send/recv.
        curl_easy_setopt(handle, CURLOPT_CONNECT_ONLY, 2L);
        curl_easy_setopt(handle, CURLOPT_CONNECTTIMEOUT, 10L);
        curl_easy_setopt(handle, CURLOPT_TCP_NODELAY, 1L);
        curl_easy_setopt(handle, CURLOPT_TCP_KEEPALIVE, 1L);
        CurlDefaults().apply(handle);
        curl_multi_add_handle(multiHandle, handle);
        this->connectionState = RelayConnectionState::connecting;
        this->update();
    }

    void RelayConnection::update() {
        if (this->connectionState == RelayConnectionState::connecting) {
            this->finishConnecting();
        }
        if (this->connectionState != RelayConnectionState::waitingForWelcome &&
            this->connectionState != RelayConnectionState::ready) {
            return;
        }
        const Clock::time_point now = Clock::now();
        if (now >= this->nextPing) {
            this->queue(this->clientFrameWriter.ping(pingToken(now)));
            this->nextPing = now + pingInterval;
        }
        this->flushOutbox();
        this->readMessages();
        if (this->connectionState == RelayConnectionState::waitingForWelcome && Clock::now() > this->welcomeDeadline) {
            this->fail("The server did not answer.");
        }
    }

    void RelayConnection::close() {
        this->releaseHandles();
        this->connectionState = RelayConnectionState::idle;
        this->relayWelcome = {};
        this->relayRefusal.reset();
        this->relayFeatures = {};
        this->failure.clear();
        this->lastRoundTrip.reset();
        this->outbox.clear();
        this->outboxBytes = 0;
        this->sentOfFirst = 0;
        this->incomingFrame.clear();
        this->boundPorts.clear();
        this->inbox.clear();
        this->inboxBytes = 0;
    }

    RelayConnectionState RelayConnection::state() const {
        return this->connectionState;
    }

    const std::string& RelayConnection::failureText() const {
        return this->failure;
    }

    const std::optional<RelayRefusal>& RelayConnection::refusal() const {
        return this->relayRefusal;
    }

    const RelayWelcome& RelayConnection::welcome() const {
        return this->relayWelcome;
    }

    void RelayConnection::bindPort(std::uint16_t port) {
        if (port == 0 || !this->boundPorts.insert(port).second) {
            return;
        }
        this->queue(this->clientFrameWriter.portBinding(port));
    }

    void RelayConnection::unbindPort(std::uint16_t port) {
        if (this->boundPorts.erase(port) == 0) {
            return;
        }
        const auto found = this->inbox.find(port);
        if (found != this->inbox.end()) {
            for (const RelayDatagram& relayDatagram : found->second) {
                this->inboxBytes -= relayDatagram.payload.size();
            }
            this->inbox.erase(found);
        }
        this->queue(this->clientFrameWriter.portUnbinding(port));
    }

    bool RelayConnection::sendDatagram(std::uint16_t sourcePort, std::uint32_t destinationAddress,
                                       std::uint16_t destinationPort, std::string_view payload) {
        if (this->connectionState != RelayConnectionState::ready || payload.empty() ||
            payload.size() > maximumRelayPayloadSize || sourcePort == 0 || destinationPort == 0 ||
            this->outboxBytes + payload.size() > outboxLimit) {
            ++this->droppedCount;
            return false;
        }
        if (!this->sendPacer.admit(payload.size(), this->isBroadcast(destinationAddress), Clock::now())) {
            return false;
        }
        this->queue(this->clientFrameWriter.datagram(sourcePort, destinationAddress, destinationPort, payload));
        ++this->sentCount;
        this->flushOutbox();
        return true;
    }

    std::optional<RelayDatagram> RelayConnection::receive(std::uint16_t port) {
        const auto found = this->inbox.find(port);
        if (found == this->inbox.end() || found->second.empty()) {
            return std::nullopt;
        }
        RelayDatagram relayDatagram = std::move(found->second.front());
        found->second.pop_front();
        this->inboxBytes -= relayDatagram.payload.size();
        return relayDatagram;
    }

    std::optional<std::chrono::milliseconds> RelayConnection::roundTrip() const {
        return this->lastRoundTrip;
    }

    std::uint64_t RelayConnection::datagramsSent() const {
        return this->sentCount;
    }

    std::uint64_t RelayConnection::datagramsReceived() const {
        return this->receivedCount;
    }

    std::uint64_t RelayConnection::datagramsDropped() const {
        return this->droppedCount;
    }

    void RelayConnection::finishConnecting() {
        int running = 0;
        curl_multi_perform(multi(this->multiHandle), &running);
        int queued = 0;
        while (CURLMsg* message = curl_multi_info_read(multi(this->multiHandle), &queued)) {
            if (message->msg != CURLMSG_DONE) {
                continue;
            }
            const CURLcode result = message->data.result;
            if (result != CURLE_OK) {
                this->fail(std::string("Cannot reach the server: ") + curl_easy_strerror(result));
                return;
            }
            // The upgrade is done; the connection stays with the easy handle for curl_ws_send/recv (it
            // stays in the multi handle too: removing it there detaches the connection).
            this->connectionState = RelayConnectionState::waitingForWelcome;
            this->welcomeDeadline = Clock::now() + welcomeTimeout;
            this->nextPing = Clock::now() + pingInterval;
            // The hello goes first, before anything the game queued meanwhile (port bindings).
            std::string hello = this->clientFrameWriter.hello(this->clientHello);
            this->outboxBytes += hello.size();
            this->outbox.push_front(std::move(hello));
            return;
        }
    }

    void RelayConnection::flushOutbox() {
        if (this->connectionState != RelayConnectionState::waitingForWelcome &&
            this->connectionState != RelayConnectionState::ready) {
            return;
        }
        while (!this->outbox.empty()) {
            const std::string& frame = this->outbox.front();
            std::size_t sent = 0;
            const CURLcode result =
                curl_ws_send(easy(this->easyHandle), frame.data() + this->sentOfFirst, frame.size() - this->sentOfFirst,
                             &sent, 0, CURLWS_BINARY);
            if (result == CURLE_AGAIN) {
                this->sentOfFirst += sent;
                return;
            }
            if (result != CURLE_OK) {
                this->fail(std::string("Lost the connection to the server: ") + curl_easy_strerror(result));
                return;
            }
            this->sentOfFirst += sent;
            if (this->sentOfFirst < frame.size()) {
                return;
            }
            this->outboxBytes -= frame.size();
            this->outbox.pop_front();
            this->sentOfFirst = 0;
        }
    }

    void RelayConnection::readMessages() {
        std::array<char, 16384> buffer{};
        for (int message = 0; message < messagesPerUpdate; ++message) {
            if (this->connectionState != RelayConnectionState::waitingForWelcome &&
                this->connectionState != RelayConnectionState::ready) {
                return;
            }
            std::size_t received = 0;
            const curl_ws_frame* frameInformation = nullptr;
            const CURLcode result =
                curl_ws_recv(easy(this->easyHandle), buffer.data(), buffer.size(), &received, &frameInformation);
            if (result == CURLE_AGAIN) {
                return;
            }
            if (result != CURLE_OK || frameInformation == nullptr) {
                this->fail(std::string("Lost the connection to the server: ") + curl_easy_strerror(result));
                return;
            }
            if ((frameInformation->flags & CURLWS_CLOSE) != 0) {
                this->fail("The server closed the connection.");
                return;
            }
            if ((frameInformation->flags & CURLWS_BINARY) == 0 && (frameInformation->flags & CURLWS_CONT) == 0) {
                // Pings (curl answers them), pongs and text: not ours.
                continue;
            }
            if (this->incomingFrame.size() + received > 65536) {
                this->fail("The server sent a message that is too large.");
                return;
            }
            this->incomingFrame.append(buffer.data(), received);
            if (frameInformation->bytesleft == 0 && (frameInformation->flags & CURLWS_CONT) == 0) {
                const std::string complete = std::move(this->incomingFrame);
                this->incomingFrame.clear();
                this->handle(complete);
            }
        }
    }

    void RelayConnection::handle(std::string_view frame) {
        auto serverMessage = this->serverMessageParser.parse(frame);
        if (!serverMessage) {
            return;
        }
        if (auto* relayWelcomeMessage = std::get_if<RelayWelcome>(&*serverMessage)) {
            if (this->connectionState == RelayConnectionState::waitingForWelcome) {
                this->relayWelcome = std::move(*relayWelcomeMessage);
                this->connectionState = RelayConnectionState::ready;
                this->sendPacer.reset(Clock::now());
            }
        } else if (auto* relayRefusalMessage = std::get_if<RelayRefusal>(&*serverMessage)) {
            std::string text = relayRefusalMessage->text;
            this->relayRefusal = std::move(*relayRefusalMessage);
            this->fail(text.empty() ? std::string("The server refused the connection.") : text);
        } else if (auto* relayDatagram = std::get_if<RelayDatagram>(&*serverMessage)) {
            if (!this->boundPorts.contains(relayDatagram->destinationPort)) {
                ++this->droppedCount;
                return;
            }
            auto& queue = this->inbox[relayDatagram->destinationPort];
            while (!queue.empty() &&
                   (this->inboxBytes + relayDatagram->payload.size() > inboxLimit || queue.size() >= inboxDatagramLimit)) {
                this->inboxBytes -= queue.front().payload.size();
                queue.pop_front();
                ++this->droppedCount;
            }
            this->inboxBytes += relayDatagram->payload.size();
            ++this->receivedCount;
            queue.push_back(std::move(*relayDatagram));
        } else if (auto* relayFeaturesMessage = std::get_if<RelayFeatures>(&*serverMessage)) {
            this->relayFeatures = *relayFeaturesMessage;
        } else if (auto* relayPong = std::get_if<RelayPong>(&*serverMessage)) {
            if (const auto sent = pingTime(relayPong->token)) {
                this->lastRoundTrip = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - *sent);
            }
        }
    }

    bool RelayConnection::sendGameReport(const GameReport& gameReport) {
        if (this->connectionState != RelayConnectionState::ready || !this->relayFeatures.takesGameReports()) {
            return false;
        }
        this->queue(this->clientFrameWriter.gameReport(gameReport));
        return true;
    }

    const RelayFeatures& RelayConnection::features() const {
        return this->relayFeatures;
    }

    void RelayConnection::queue(std::string frame) {
        this->outboxBytes += frame.size();
        this->outbox.push_back(std::move(frame));
    }

    bool RelayConnection::isBroadcast(std::uint32_t destinationAddress) const {
        return destinationAddress == 0xFFFFFFFFu ||
               destinationAddress == (this->relayWelcome.virtualAddress | ~this->relayWelcome.netmask);
    }

    void RelayConnection::fail(std::string text) {
        this->releaseHandles();
        this->connectionState = RelayConnectionState::failed;
        this->failure = std::move(text);
        this->outbox.clear();
        this->outboxBytes = 0;
        this->sentOfFirst = 0;
    }

    void RelayConnection::releaseHandles() {
        if (this->multiHandle != nullptr && this->easyHandle != nullptr) {
            curl_multi_remove_handle(multi(this->multiHandle), easy(this->easyHandle));
        }
        if (this->easyHandle != nullptr) {
            curl_easy_cleanup(easy(this->easyHandle));
            this->easyHandle = nullptr;
        }
        if (this->multiHandle != nullptr) {
            curl_multi_cleanup(multi(this->multiHandle));
            this->multiHandle = nullptr;
        }
    }

}
