#include "end_online/poll_schedule.h"

#include <algorithm>

namespace end_online {

    void PollSchedule::start(Clock::time_point now, std::chrono::seconds interval, std::chrono::seconds lifetime) {
        this->baseInterval = std::clamp(interval, std::chrono::seconds(1), maximumInterval);
        this->currentInterval = this->baseInterval;
        this->next = now + this->currentInterval;
        this->deadline = now + lifetime;
    }

    bool PollSchedule::due(Clock::time_point now) const {
        return now >= this->next && !this->expired(now);
    }

    void PollSchedule::asked(Clock::time_point now) {
        this->next = now + this->currentInterval;
    }

    void PollSchedule::slowDown() {
        this->currentInterval = std::min(this->currentInterval * 2, maximumInterval);
    }

    void PollSchedule::answered() {
        this->currentInterval = this->baseInterval;
    }

    bool PollSchedule::expired(Clock::time_point now) const {
        return now >= this->deadline;
    }

    std::chrono::seconds PollSchedule::interval() const {
        return this->currentInterval;
    }

}
