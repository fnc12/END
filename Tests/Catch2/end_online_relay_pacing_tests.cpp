// GeneralsX @bugfix fnc12 11/12/2026 END online: the game keeps its datagrams within the relay's limits
// (end_online::RelaySendPacer). The CI's 4-player online test failed in the lobby: the host sent the map to three
// players at once, the relay dropped what was over its limits, the host's file transfer resent it, and the relay
// disconnected the host ("Too much traffic.") before the game started.
#include <catch2/catch_all.hpp>

#include "end_online/rate_bucket.h"
#include "end_online/relay_send_pacer.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <deque>
#include <optional>
#include <random>

using namespace end_online;
using namespace std::chrono_literals;

namespace {
    using Clock = std::chrono::steady_clock;

    // What the relay saw of one sender's traffic.
    struct RelayTally {
        std::size_t delivered = 0;
        std::size_t dropped = 0;
        Clock::duration finished{};
    };

    // The stock LAN file transfer of a map to several players, as the relay counts it: `datagrams` pieces of
    // `payloadSize` bytes are queued at once and the sender writes what it may each millisecond (all of them with
    // no pacer, as a LAN socket takes them); the relay (its default limits, the END server's rate_limits.h) counts
    // each at its arrival, 0 to 400 ms after it was sent and in order (one WebSocket); a piece it dropped goes
    // again 2 seconds later (Connection's retry time). One simulated minute at most.
    RelayTally
    transferThroughRelay(std::size_t datagrams, std::size_t payloadSize, std::optional<RelaySendPacer> pacer) {
        const Clock::time_point start{};
        RateBucket relayDatagrams(RelaySendPacer::relayDatagramBurst, RelaySendPacer::relayDatagramsPerSecond, start);
        RateBucket relayBytes(RelaySendPacer::relayByteBurst, RelaySendPacer::relayBytesPerSecond, start);
        std::mt19937 random(1);
        std::uniform_int_distribution<int> delayMilliseconds(0, 400);
        // When each waiting piece may go; a resend is due later than everything already waiting, so this stays sorted.
        std::deque<Clock::time_point> pending(datagrams, start);
        Clock::time_point lastArrival = start;
        RelayTally relayTally;
        for (Clock::time_point now = start; now < start + 60s && !pending.empty(); now += 1ms) {
            while (!pending.empty() && pending.front() <= now) {
                if (pacer && !pacer->admit(payloadSize, false, now)) {
                    break;
                }
                pending.pop_front();
                lastArrival = std::max(lastArrival, now + std::chrono::milliseconds(delayMilliseconds(random)));
                if (relayDatagrams.take(1, lastArrival) &&
                    relayBytes.take(static_cast<double>(payloadSize), lastArrival)) {
                    ++relayTally.delivered;
                    relayTally.finished = lastArrival - start;
                } else {
                    ++relayTally.dropped;
                    pending.push_back(now + 2s);
                }
            }
        }
        return relayTally;
    }
}

TEST_CASE("EndOnline: a rate bucket starts full, refills at its rate and never above its capacity") {
    const Clock::time_point start{};
    RateBucket bucket(3, 2, start);
    CHECK(bucket.take(3, start));
    CHECK_FALSE(bucket.take(1, start));
    CHECK_FALSE(bucket.has(1, start + 400ms));
    CHECK(bucket.take(1, start + 500ms));
    CHECK(bucket.has(3, start + 10s));
    CHECK_FALSE(bucket.has(3.5, start + 10s));
}

TEST_CASE("EndOnline: the pacer keeps under the relay's rates, bursts and broadcast limit") {
    const Clock::time_point start{};
    RelaySendPacer pacer(start);
    std::size_t burst = 0;
    while (pacer.admit(100, false, start)) {
        ++burst;
    }
    CHECK(burst == static_cast<std::size_t>(RelaySendPacer::relayDatagramBurst * RelaySendPacer::burstShare));
    // A second later: the rate's share of the relay's, no more.
    std::size_t inSecond = 0;
    for (Clock::time_point now = start + 1ms; now <= start + 1s; now += 1ms) {
        while (pacer.admit(100, false, now)) {
            ++inSecond;
        }
    }
    CHECK(inSecond <=
          static_cast<std::size_t>(RelaySendPacer::relayDatagramsPerSecond * RelaySendPacer::rateShare) + 1);
    CHECK(inSecond >=
          static_cast<std::size_t>(RelaySendPacer::relayDatagramsPerSecond * RelaySendPacer::rateShare) - 1);

    // Big datagrams meet the byte limit first.
    RelaySendPacer bytesPacer(start);
    std::size_t big = 0;
    while (bytesPacer.admit(1200, false, start)) {
        ++big;
    }
    CHECK(big == static_cast<std::size_t>(RelaySendPacer::relayByteBurst * RelaySendPacer::burstShare / 1200));

    // Broadcasts have their own, smaller limit; a refused broadcast takes nothing from the rest.
    RelaySendPacer broadcastPacer(start);
    std::size_t broadcasts = 0;
    while (broadcastPacer.admit(100, true, start)) {
        ++broadcasts;
    }
    CHECK(broadcasts == static_cast<std::size_t>(RelaySendPacer::relayBroadcastBurst * RelaySendPacer::burstShare));
    CHECK(broadcastPacer.admit(100, false, start));

    // A new connection starts with full buckets.
    pacer.reset(start + 2s);
    CHECK(pacer.admit(100, false, start + 2s));
}

TEST_CASE("EndOnline: a 2 MB map to three players through the relay: nothing over its limits with the pacer") {
    // 2.2 MB in pieces of 480 bytes, to three players (the Hormuz map of the CI's 4-player online test).
    const std::size_t pieces = 3 * (2200 * 1024 / 480);
    const RelayTally unpaced = transferThroughRelay(pieces, 480, std::nullopt);
    // The bug as the CI saw it: the relay drops thousands of the host's datagrams (it disconnects a client after
    // 20000 in a minute; the game's own resends of the lost pieces add to these).
    CHECK(unpaced.dropped > 10000);

    const RelayTally paced = transferThroughRelay(pieces, 480, RelaySendPacer(Clock::time_point{}));
    CHECK(paced.dropped == 0);
    CHECK(paced.delivered == pieces);
    // Still quick: well within the game's two minute transfer timeout.
    CHECK(paced.finished < 15s);
}
