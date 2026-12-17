/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

////////////////////////////////////////////////////////////////////////////////
//                                                                            //
//  (c) 2001-2003 Electronic Arts Inc.                                        //
//                                                                            //
////////////////////////////////////////////////////////////////////////////////

// Win32LANInterface.cpp ///////////////////////////////////////////////////////
// Windows implementation of local network interface operations
////////////////////////////////////////////////////////////////////////////////

#include "Win32Device/Common/Win32LANInterface.h"
#include "GameNetwork/OnlineRelay.h"

#include <array>

// GeneralsX @feature Mr. Meesseeks 17/09/2026 Windows fallback implementation of LAN interface device operations.
// Preserves existing Windows behavior (IPEnumeration relies on gethostname/gethostbyname, LANAPI falls back to m_broadcastAddr).
Int Win32LANInterface::getLocalHostAddresses(UnsignedInt* outAddrs, Int maxAddrs) {
    (void)outAddrs;
    (void)maxAddrs;
    return 0;
}

Int Win32LANInterface::getSubnetBroadcastAddresses(UnsignedInt localIP, UnsignedInt* outAddrs, Int maxAddrs) {
    (void)localIP;
    (void)outAddrs;
    (void)maxAddrs;
    return 0;
}

// GeneralsX @bugfix Mr. Meesseeks 29/09/2026 Windows fallback for real local adapter matching (excluding loopback).
Bool Win32LANInterface::isRealLocalInterfaceAddress(UnsignedInt ip) {
    if (ip == 0 || (ip >> 24) == 127) {
        return FALSE;
    }
#ifdef _WIN32
    // GeneralsX @refactor fnc12 07/12/2026 std::array instead of a C array.
    std::array<UnsignedInt, 16> addrs{};
    Int count = getLocalHostAddresses(addrs.data(), static_cast<Int>(addrs.size()));
    for (Int i = 0; i < count; ++i) {
        if (addrs.at(i) == ip) {
            return TRUE;
        }
    }
#endif
    return FALSE;
}

// GeneralsX @bugfix Mr. Meesseeks 29/09/2026 Windows fallback test for local host IPv4 address.
Bool Win32LANInterface::isLocalHostAddress(UnsignedInt ip) {
    if (ip == 0) {
        return FALSE;
    }
    // 127.0.0.0/8 loopback range
    if ((ip >> 24) == 127) {
        return TRUE;
    }
    return isRealLocalInterfaceAddress(ip);
}

Int LANInterfaceDevice::getLocalHostAddresses(UnsignedInt* outAddrs, Int maxAddrs) {
    // GeneralsX @feature fnc12 07/12/2026 END online: the virtual address on the relay (GameNetwork/OnlineRelay.h).
    if (TheOnlineRelay.isActive()) {
        return TheOnlineRelay.localHostAddresses(outAddrs, maxAddrs);
    }
    return Win32LANInterface::getLocalHostAddresses(outAddrs, maxAddrs);
}

Int LANInterfaceDevice::getSubnetBroadcastAddresses(UnsignedInt localIP, UnsignedInt* outAddrs, Int maxAddrs) {
    // GeneralsX @feature fnc12 07/12/2026 END online: the room's broadcast address on the relay.
    if (TheOnlineRelay.isActive()) {
        if (outAddrs == nullptr || maxAddrs <= 0 || TheOnlineRelay.broadcastAddress() == 0) {
            return 0;
        }
        outAddrs[0] = TheOnlineRelay.broadcastAddress();
        return 1;
    }
    return Win32LANInterface::getSubnetBroadcastAddresses(localIP, outAddrs, maxAddrs);
}

Bool LANInterfaceDevice::isLocalHostAddress(UnsignedInt ip) {
    // GeneralsX @feature fnc12 07/12/2026 END online: only the virtual address is this machine's.
    if (TheOnlineRelay.isActive()) {
        return ip != 0 && ip == TheOnlineRelay.virtualAddress();
    }
    return Win32LANInterface::isLocalHostAddress(ip);
}

Bool LANInterfaceDevice::isRealLocalInterfaceAddress(UnsignedInt ip) {
    // GeneralsX @feature fnc12 07/12/2026 END online: only the virtual address is this machine's.
    if (TheOnlineRelay.isActive()) {
        return ip != 0 && ip == TheOnlineRelay.virtualAddress();
    }
    return Win32LANInterface::isRealLocalInterfaceAddress(ip);
}
