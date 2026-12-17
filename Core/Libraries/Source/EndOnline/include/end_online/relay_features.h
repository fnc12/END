#pragma once

#include <cstdint>

namespace end_online {

    // GeneralsX @feature fnc12 13/12/2026 What the relay takes beyond the first online build's messages (the server's
    // features message, sent after the welcome; docs/protocol.md there, "Additions to version 1"). A client sends a
    // new message only to a server that announced it.
    struct RelayFeatures {
        static constexpr std::uint32_t gameReportsBit = 1u << 0;

        std::uint32_t bits = 0;

        bool takesGameReports() const {
            return (this->bits & gameReportsBit) != 0;
        }

        bool operator==(const RelayFeatures&) const = default;
    };

}
