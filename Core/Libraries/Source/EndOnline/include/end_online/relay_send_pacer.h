#pragma once

#include "end_online/rate_bucket.h"

#include <chrono>
#include <cstddef>

namespace end_online {

    // Keeps the game's datagrams within the END relay's per-connection limits, as a UDP socket's full send buffer
    // would: a datagram over them is not sent now (RelayConnection::sendDatagram fails, the game's Transport keeps
    // it and tries again on its next update). The relay drops a datagram over its limits and disconnects a client
    // that keeps sending over them ("Too much traffic.", the END server's src/relay/rate_limits.h); the stock LAN
    // code has no pacing of its own (a map's file transfer queues every piece at once and resends unanswered ones
    // every 2 seconds), so without this a host sending its map to three players was disconnected in the lobby.
    //
    // The pace is under the relay's: its rates at 75% and its bursts at half. The relay counts at arrival, which can
    // bunch datagrams sent apart; the half of the relay's burst left over absorbs up to a second of such bunching
    // (2000 datagrams at 1500 a second, 2 MB at 768 KB a second).
    class RelaySendPacer {
      public:
        using Clock = std::chrono::steady_clock;

        // The relay's defaults (rate_limits.h: 2000 datagrams a second, burst 4000; 1 MB a second, burst 4 MB;
        // broadcasts 20 a second, burst 60).
        static constexpr double relayDatagramsPerSecond = 2000;
        static constexpr double relayDatagramBurst = 4000;
        static constexpr double relayBytesPerSecond = 1024 * 1024;
        static constexpr double relayByteBurst = 4 * 1024 * 1024;
        static constexpr double relayBroadcastsPerSecond = 20;
        static constexpr double relayBroadcastBurst = 60;

        static constexpr double rateShare = 0.75;
        static constexpr double burstShare = 0.5;

        explicit RelaySendPacer(Clock::time_point now = Clock::now());

        // Starts over with full buckets (a new connection).
        void reset(Clock::time_point now);

        // A datagram of `payloadSize` bytes (a broadcast or not) may go now; if so, it is counted.
        bool admit(std::size_t payloadSize, bool broadcast, Clock::time_point now);

      private:
        RateBucket datagramBucket;
        RateBucket byteBucket;
        RateBucket broadcastBucket;
    };

}
