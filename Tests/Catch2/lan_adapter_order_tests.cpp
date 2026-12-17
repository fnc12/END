// GeneralsX @bugfix fnc12 07/12/2026 The adapter the LAN lobby plays on when none is chosen
// (Core/GameEngine/Include/GameNetwork/LanAdapterOrder.h).
#include <catch2/catch_all.hpp>

#include "GameNetwork/LanAdapterOrder.h"

namespace {
    constexpr std::uint32_t address(std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d) {
        return (a << 24) | (b << 16) | (c << 8) | d;
    }
}

TEST_CASE("LanAdapterOrder: the default route's adapter comes before a lower virtual one") {
    // The owner's Windows PC: VirtualBox's host-only adapter and the Wi-Fi of the LAN. EA's order put
    // 192.168.56.1 first and the lobby played on it.
    const std::vector<std::uint32_t> ordered =
        LanAdapterOrder::order({address(192, 168, 68, 109), address(192, 168, 56, 1)}, address(192, 168, 68, 109));
    CHECK(ordered == std::vector<std::uint32_t>{address(192, 168, 68, 109), address(192, 168, 56, 1)});
}

TEST_CASE("LanAdapterOrder: a Mac with Parallels' adapters") {
    const std::vector<std::uint32_t> ordered =
        LanAdapterOrder::order({address(192, 168, 68, 103), address(10, 211, 55, 2), address(10, 37, 129, 2)},
                               address(192, 168, 68, 103));
    CHECK(ordered ==
          std::vector<std::uint32_t>{address(192, 168, 68, 103), address(10, 37, 129, 2), address(10, 211, 55, 2)});
}

TEST_CASE("LanAdapterOrder: without a known default route EA's ascending order stays") {
    const std::vector<std::uint32_t> addresses{address(192, 168, 68, 109),
                                               address(192, 168, 56, 1),
                                               address(192, 168, 56, 1)};
    CHECK(LanAdapterOrder::order(addresses, 0) ==
          std::vector<std::uint32_t>{address(192, 168, 56, 1), address(192, 168, 68, 109)});
    CHECK(LanAdapterOrder::order(addresses, address(10, 0, 0, 1)) ==
          std::vector<std::uint32_t>{address(192, 168, 56, 1), address(192, 168, 68, 109)});
}
