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
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameNetwork/IPEnumeration.h"
#include "GameNetwork/LanAdapterOrder.h"
#include "GameNetwork/udp.h"
#include "GameNetwork/networkutil.h"
#include "GameClient/ClientInstance.h"

#include "GameNetwork/LANInterfaceDevice.h"
#include "GameNetwork/OnlineRelay.h"

#include <array>

IPEnumeration::IPEnumeration() {
    m_IPlist = nullptr;
    m_isWinsockInitialized = false;
}

IPEnumeration::~IPEnumeration() {
    if (m_isWinsockInitialized) {
        WSACleanup();
        m_isWinsockInitialized = false;
    }

    EnumeratedIP* ip = m_IPlist;
    while (ip) {
        ip = ip->getNext();
        deleteInstance(m_IPlist);
        m_IPlist = ip;
    }
}

EnumeratedIP* IPEnumeration::getAddresses() {
    if (m_IPlist) {
        return m_IPlist;
    }

    // GeneralsX @feature fnc12 07/12/2026 END online: the game's only address is its virtual one on the relay
    // (GameNetwork/OnlineRelay.h), also for multi-instance runs.
    if (TheOnlineRelay.isActive()) {
        const UnsignedInt virtualAddress = TheOnlineRelay.virtualAddress();
        if (virtualAddress != 0) {
            addNewIP((UnsignedByte)((virtualAddress >> 24) & 0xFF),
                     (UnsignedByte)((virtualAddress >> 16) & 0xFF),
                     (UnsignedByte)((virtualAddress >> 8) & 0xFF),
                     (UnsignedByte)(virtualAddress & 0xFF));
        }
        return m_IPlist;
    }

    if (!m_isWinsockInitialized) {
        WORD verReq = MAKEWORD(2, 2);
        WSADATA wsadata;

        int err = WSAStartup(verReq, &wsadata);
        if (err != 0) {
            return nullptr;
        }

        if ((LOBYTE(wsadata.wVersion) != 2) || (HIBYTE(wsadata.wVersion) != 2)) {
            WSACleanup();
            return nullptr;
        }
        m_isWinsockInitialized = true;
    }

    // TheSuperHackers @feature Add one unique local host IP address for each multi client instance.
    if (rts::ClientInstance::isMultiInstance()) {
        const UnsignedInt id = rts::ClientInstance::getInstanceId();
        addNewIP(127, (UnsignedByte)(id >> 16), (UnsignedByte)(id >> 8), (UnsignedByte)(id));
    }

    // GeneralsX @refactor Mr. Meesseeks 17/09/2026 Enumerate local IPv4 interfaces via LANInterfaceDevice platform abstraction.
    // GeneralsX @refactor fnc12 07/12/2026 std::array instead of a C array.
    std::array<UnsignedInt, 16> addresses;
    const Int count = LANInterfaceDevice::getLocalHostAddresses(addresses.data(), static_cast<Int>(addresses.size()));
    for (Int i = 0; i < count; ++i) {
        const UnsignedInt hostAddr = addresses.at(i);
        addNewIP((UnsignedByte)((hostAddr >> 24) & 0xFF),
                 (UnsignedByte)((hostAddr >> 16) & 0xFF),
                 (UnsignedByte)((hostAddr >> 8) & 0xFF),
                 (UnsignedByte)(hostAddr & 0xFF));
    }

    if (m_IPlist) {
        putDefaultRouteFirst();
        return m_IPlist;
    }

    // get the local machine's host name
    char hostname[256];
    if (gethostname(hostname, sizeof(hostname))) {
        DEBUG_LOG(("Failed call to gethostname; WSAGetLastError returned %d", WSAGetLastError()));
        return m_IPlist;
    }
    DEBUG_LOG(("Hostname is '%s'", hostname));

    // get host information from the host name
    hostent* hostEnt = gethostbyname(hostname);
    if (hostEnt == nullptr) {
        DEBUG_LOG(("Failed call to gethostbyname; WSAGetLastError returned %d", WSAGetLastError()));
        return m_IPlist;
    }

    // sanity-check the length of the IP adress
    if (hostEnt->h_length != 4) {
        DEBUG_LOG(("gethostbyname returns oddly-sized IP addresses!"));
        return m_IPlist;
    }

    // construct a list of addresses
    int numAddresses = 0;
    char* entry;
    while ((entry = hostEnt->h_addr_list[numAddresses++]) != nullptr) {
        addNewIP((UnsignedByte)entry[0], (UnsignedByte)entry[1], (UnsignedByte)entry[2], (UnsignedByte)entry[3]);
    }

    putDefaultRouteFirst();
    return m_IPlist;
}

// GeneralsX @bugfix fnc12 07/12/2026 The source address of a UDP socket connected to a public address: the one
// of the adapter the system routes other networks through. Connecting a UDP socket sends nothing. 0 when unknown.
UnsignedInt IPEnumeration::getDefaultRouteAddress() {
#if defined(__EMSCRIPTEN__)
    return 0;
#else
#ifdef _WIN32
    const SOCKET probe = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (probe == INVALID_SOCKET) {
        return 0;
    }
    using socklen_t = int;
#else
    const int probe = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (probe < 0) {
        return 0;
    }
#endif
    sockaddr_in remote = {};
    remote.sin_family = AF_INET;
    remote.sin_port = htons(53);
    remote.sin_addr.s_addr = htonl(AssembleIp(8, 8, 8, 8));
    UnsignedInt address = 0;
    if (connect(probe, reinterpret_cast<const sockaddr*>(&remote), sizeof(remote)) == 0) {
        sockaddr_in local = {};
        socklen_t length = sizeof(local);
        if (getsockname(probe, reinterpret_cast<sockaddr*>(&local), &length) == 0) {
            address = ntohl(local.sin_addr.s_addr);
        }
    }
#ifdef _WIN32
    closesocket(probe);
#else
    close(probe);
#endif
    return address;
#endif
}

// GeneralsX @bugfix fnc12 07/12/2026 The default route's adapter first (GameNetwork/LanAdapterOrder.h), unless this is a
// "multi instance" client, whose own 127.0.0.x address is meant to be the one it plays on.
void IPEnumeration::putDefaultRouteFirst() {
    if (m_IPlist == nullptr || m_IPlist->getNext() == nullptr || rts::ClientInstance::isMultiInstance()) {
        return;
    }
    std::vector<std::uint32_t> addresses;
    for (EnumeratedIP* current = m_IPlist; current != nullptr; current = current->getNext()) {
        addresses.push_back(current->getIP());
    }
    const std::vector<std::uint32_t> ordered = LanAdapterOrder::order(addresses, getDefaultRouteAddress());
    EnumeratedIP* head = nullptr;
    EnumeratedIP* tail = nullptr;
    for (const std::uint32_t address: ordered) {
        EnumeratedIP* node = m_IPlist;
        while (node != nullptr && node->getIP() != address) {
            node = node->getNext();
        }
        if (node == nullptr) {
            continue;
        }
        // Unlink it from the old list and append it to the new one.
        if (node == m_IPlist) {
            m_IPlist = node->getNext();
        } else {
            EnumeratedIP* previous = m_IPlist;
            while (previous->getNext() != node) {
                previous = previous->getNext();
            }
            previous->setNext(node->getNext());
        }
        node->setNext(nullptr);
        if (tail == nullptr) {
            head = node;
        } else {
            tail->setNext(node);
        }
        tail = node;
    }
    // Nothing is left behind (ordered holds every address of the list), but keep any node all the same.
    if (tail != nullptr) {
        tail->setNext(m_IPlist);
    }
    m_IPlist = head != nullptr ? head : m_IPlist;
}

void IPEnumeration::addNewIP(UnsignedByte a, UnsignedByte b, UnsignedByte c, UnsignedByte d) {
    UnsignedInt ip = AssembleIp(a, b, c, d);
    for (EnumeratedIP* current = m_IPlist; current != nullptr; current = current->getNext()) {
        if (current->getIP() == ip) {
            /* 			fprintf(stderr, "[LAN86] addNewIP duplicate-skip %d.%d.%d.%d\n", (int)a, (int)b, (int)c, (int)d); */
            return;
        }
    }

    EnumeratedIP* newIP = newInstance(EnumeratedIP);

    AsciiString str;
    str.format("%d.%d.%d.%d", (int)a, (int)b, (int)c, (int)d);

    newIP->setIPstring(str);
    newIP->setIP(ip);

    DEBUG_LOG(("IP: 0x%8.8X (%s)", ip, str.str()));
    /* 	fprintf(stderr, "[LAN86] addNewIP accepted %s numeric=0x%8.8X\n", str.str(), ip); */

    // Add the IP to the list in ascending order
    if (!m_IPlist) {
        m_IPlist = newIP;
        newIP->setNext(nullptr);
    } else {
        if (newIP->getIP() < m_IPlist->getIP()) {
            newIP->setNext(m_IPlist);
            m_IPlist = newIP;
        } else {
            EnumeratedIP* p = m_IPlist;
            while (p->getNext() && p->getNext()->getIP() < newIP->getIP()) {
                p = p->getNext();
            }
            newIP->setNext(p->getNext());
            p->setNext(newIP);
        }
    }
}

AsciiString IPEnumeration::getMachineName() {
    if (!m_isWinsockInitialized) {
        WORD verReq = MAKEWORD(2, 2);
        WSADATA wsadata;

        int err = WSAStartup(verReq, &wsadata);
        if (err != 0) {
            return "";
        }

        if ((LOBYTE(wsadata.wVersion) != 2) || (HIBYTE(wsadata.wVersion) != 2)) {
            WSACleanup();
            return "";
        }
        m_isWinsockInitialized = true;
    }

    // get the local machine's host name
    char hostname[256];
    if (gethostname(hostname, sizeof(hostname))) {
        DEBUG_LOG(("Failed call to gethostname; WSAGetLastError returned %d", WSAGetLastError()));
        return "";
    }

    return AsciiString(hostname);
}
