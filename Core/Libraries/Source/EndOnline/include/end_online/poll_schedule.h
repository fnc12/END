#pragma once

#include <chrono>

namespace end_online {

    // When the game asks the server again whether the bot login is confirmed: every `interval` (the
    // server says 2 seconds), slower after a "too many requests" or no answer (doubling, at most 16
    // seconds), until the login's lifetime is over. The clock is passed in (tests choose the time).
    class PollSchedule {
      public:
        using Clock = std::chrono::steady_clock;

        static constexpr std::chrono::seconds maximumInterval{16};

        void start(Clock::time_point now, std::chrono::seconds interval, std::chrono::seconds lifetime);

        // Time to ask (and not expired).
        bool due(Clock::time_point now) const;

        // A question went out now: the next one after the interval.
        void asked(Clock::time_point now);

        // The server was busy or did not answer: the interval doubles.
        void slowDown();

        // The server answered (pending): back to the usual interval.
        void answered();

        bool expired(Clock::time_point now) const;

        std::chrono::seconds interval() const;

      private:
        std::chrono::seconds baseInterval{2};
        std::chrono::seconds currentInterval{2};
        Clock::time_point next{};
        Clock::time_point deadline{};
    };

}
