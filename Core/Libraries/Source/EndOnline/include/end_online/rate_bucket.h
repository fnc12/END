#pragma once

#include <chrono>

namespace end_online {

    // A token bucket: holds at most `capacity` tokens and gains `refillPerSecond` each second, starting full. The
    // same rule as the END relay server's per-connection limits (its src/relay/token_bucket.h), so the game can
    // keep under them. The clock is passed in (tests choose the time).
    class RateBucket {
      public:
        using Clock = std::chrono::steady_clock;

        RateBucket(double capacity, double refillPerSecond, Clock::time_point now);

        // At least `cost` tokens are there now (nothing is taken).
        bool has(double cost, Clock::time_point now);

        // Takes `cost` tokens if there are that many; false (and nothing taken) otherwise.
        bool take(double cost, Clock::time_point now);

      private:
        void refill(Clock::time_point now);

        double capacity;
        double refillPerSecond;
        double tokens;
        Clock::time_point lastRefill;
    };

}
