#include "end_online/relay_send_pacer.h"

namespace end_online {

    RelaySendPacer::RelaySendPacer(Clock::time_point now)
        : datagramBucket(relayDatagramBurst * burstShare, relayDatagramsPerSecond * rateShare, now),
          byteBucket(relayByteBurst * burstShare, relayBytesPerSecond * rateShare, now),
          broadcastBucket(relayBroadcastBurst * burstShare, relayBroadcastsPerSecond * rateShare, now) {}

    void RelaySendPacer::reset(Clock::time_point now) {
        *this = RelaySendPacer(now);
    }

    bool RelaySendPacer::admit(std::size_t payloadSize, bool broadcast, Clock::time_point now) {
        const double bytes = static_cast<double>(payloadSize);
        if (!this->datagramBucket.has(1, now) || !this->byteBucket.has(bytes, now) ||
            (broadcast && !this->broadcastBucket.has(1, now))) {
            return false;
        }
        this->datagramBucket.take(1, now);
        this->byteBucket.take(bytes, now);
        if (broadcast) {
            this->broadcastBucket.take(1, now);
        }
        return true;
    }

}
