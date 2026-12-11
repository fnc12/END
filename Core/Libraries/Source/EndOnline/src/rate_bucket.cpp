#include "end_online/rate_bucket.h"

#include <algorithm>

namespace end_online {

    RateBucket::RateBucket(double capacity, double refillPerSecond, Clock::time_point now)
        : capacity(capacity), refillPerSecond(refillPerSecond), tokens(capacity), lastRefill(now) {}

    bool RateBucket::has(double cost, Clock::time_point now) {
        this->refill(now);
        return cost <= this->tokens;
    }

    bool RateBucket::take(double cost, Clock::time_point now) {
        if (!this->has(cost, now)) {
            return false;
        }
        this->tokens -= cost;
        return true;
    }

    void RateBucket::refill(Clock::time_point now) {
        if (now <= this->lastRefill) {
            return;
        }
        const std::chrono::duration<double> elapsed = now - this->lastRefill;
        this->tokens = std::min(this->capacity, this->tokens + elapsed.count() * this->refillPerSecond);
        this->lastRefill = now;
    }

}
