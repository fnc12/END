#pragma once

#include <chrono>
#include <cstdint>

// The agent server's defaults (README "Agent server").
namespace end_editor::agent {

    inline constexpr std::uint16_t defaultPort = 47800;

    inline constexpr std::chrono::milliseconds defaultTimeout{30000};

    inline constexpr std::chrono::milliseconds maxTimeout{600000};
}
