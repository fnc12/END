#pragma once

#include "end_online/client_frame_writer.h"
#include "end_online/client_hello.h"
#include "end_online/game_report.h"
#include "end_online/relay_features.h"
#include "end_online/relay_connection_state.h"
#include "end_online/relay_datagram.h"
#include "end_online/relay_refusal.h"
#include "end_online/relay_send_pacer.h"
#include "end_online/relay_welcome.h"
#include "end_online/server_message_parser.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>

namespace end_online {

    // The game's one connection to the END relay: a WebSocket (wss:// or ws://) through libcurl, never
    // blocking and with no thread of its own. update() does a little of everything that is ready
    // (connect, TLS, send, receive) and returns; the game calls it from its own loop (the UDP class
    // does, on every read and write, see OnlineRelay in the engine). curl resolves host names on a
    // helper thread of its own; nothing else runs outside the caller.
    //
    // Datagrams for ports the game opened wait in an inbox per port until receive() takes them; the
    // inbox is bounded (the oldest are dropped first, as a full socket buffer would). Outgoing frames
    // that the socket cannot take yet wait in an outbox, also bounded (sendDatagram() then fails, as a
    // full UDP send buffer does). Every 5 seconds a ping keeps the connection alive and measures the
    // round trip to the relay.
    class RelayConnection {
      public:
        RelayConnection();

        ~RelayConnection();

        RelayConnection(const RelayConnection&) = delete;

        RelayConnection& operator=(const RelayConnection&) = delete;

        // Starts connecting to `url` (ws://host:port/relay or wss://host/relay); `clientHello` is sent
        // once connected. Closes any earlier connection first.
        void connect(std::string_view url, ClientHello clientHello);

        void update();

        // Closes the connection (if any) and forgets everything; the state becomes idle.
        void close();

        RelayConnectionState state() const;

        // Why the state is failed, for the player.
        const std::string& failureText() const;

        // The relay's refusal, when that is why the state is failed.
        const std::optional<RelayRefusal>& refusal() const;

        // Valid once ready.
        const RelayWelcome& welcome() const;

        void bindPort(std::uint16_t port);

        void unbindPort(std::uint16_t port);

        // False when the datagram cannot be queued (not ready, the outbox is full, too big) or cannot go yet (over
        // the relay's rate limits, RelaySendPacer: the caller tries again later, as with a full UDP send buffer).
        bool sendDatagram(std::uint16_t sourcePort,
                          std::uint32_t destinationAddress,
                          std::uint16_t destinationPort,
                          std::string_view payload);

        // GeneralsX @feature fnc12 13/12/2026 The match's game report (0x06), queued only when the connection is ready
        // and the server's features take reports (RelayFeatures); false otherwise (an older server: nothing is sent,
        // since it would refuse an unknown message and close the connection).
        bool sendGameReport(const GameReport& gameReport);

        // What the server announced it takes (nothing before its features message).
        const RelayFeatures& features() const;

        // The oldest datagram that arrived for `port`, if any.
        std::optional<RelayDatagram> receive(std::uint16_t port);

        // The last measured round trip to the relay (nothing before the first pong).
        std::optional<std::chrono::milliseconds> roundTrip() const;

        std::uint64_t datagramsSent() const;

        std::uint64_t datagramsReceived() const;

        std::uint64_t datagramsDropped() const;

      private:
        using Clock = std::chrono::steady_clock;

        void finishConnecting();

        void flushOutbox();

        void readMessages();

        void handle(std::string_view frame);

        void queue(std::string frame);

        void fail(std::string text);

        // The datagram goes to every player of the room (the room's broadcast address, or 255.255.255.255).
        bool isBroadcast(std::uint32_t destinationAddress) const;

        void releaseHandles();

        // libcurl's easy and multi handles (C handles: CURL* and CURLM*).
        void* easyHandle = nullptr;
        void* multiHandle = nullptr;
        RelayConnectionState connectionState = RelayConnectionState::idle;
        ClientHello clientHello;
        RelayWelcome relayWelcome;
        std::optional<RelayRefusal> relayRefusal;
        RelayFeatures relayFeatures;
        std::string failure;
        Clock::time_point welcomeDeadline;
        Clock::time_point nextPing;
        std::optional<std::chrono::milliseconds> lastRoundTrip;
        ClientFrameWriter clientFrameWriter;
        ServerMessageParser serverMessageParser;
        std::deque<std::string> outbox;
        std::size_t outboxBytes = 0;
        // Bytes of the outbox's first frame that curl took already.
        std::size_t sentOfFirst = 0;
        std::string incomingFrame;
        std::set<std::uint16_t> boundPorts;
        std::map<std::uint16_t, std::deque<RelayDatagram>> inbox;
        std::size_t inboxBytes = 0;
        std::uint64_t sentCount = 0;
        std::uint64_t receivedCount = 0;
        std::uint64_t droppedCount = 0;
        RelaySendPacer sendPacer;
    };

}
