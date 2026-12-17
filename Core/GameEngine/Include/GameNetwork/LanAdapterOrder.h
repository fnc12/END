/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// GeneralsX @bugfix fnc12 07/12/2026 The order of the network adapters the LAN lobby and the Options menu offer.
//
// When no LAN address is chosen in Options, the LAN lobby plays on the first address of IPEnumeration (and the
// Options menu saves that one as the choice the first time it opens). EA's list is in ascending numeric order, so
// the first was the lowest address: a VirtualBox, Parallels, VMware, Hyper-V or Docker adapter (192.168.56.1,
// 10.211.55.2, 10.37.129.2, 172.17.0.1, ...) whenever the machine has one, and the lobby then neither saw nor was
// seen by the other players on the real LAN. The address the system reaches other networks from (its default
// route) now comes first; the others keep EA's order.
// Standalone (no engine types): Tests/Catch2/lan_adapter_order_tests.cpp.

#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

namespace LanAdapterOrder {
    // The addresses in ascending order without duplicates, except that defaultRouteAddress (0: unknown) comes first
    // when it is one of them.
    inline std::vector<std::uint32_t> order(std::vector<std::uint32_t> addresses, std::uint32_t defaultRouteAddress) {
        std::sort(addresses.begin(), addresses.end());
        addresses.erase(std::unique(addresses.begin(), addresses.end()), addresses.end());
        const auto found = std::find(addresses.begin(), addresses.end(), defaultRouteAddress);
        if (defaultRouteAddress != 0 && found != addresses.end()) {
            std::rotate(addresses.begin(), found, found + 1);
        }
        return addresses;
    }
}
