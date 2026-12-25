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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/TestMapCrcTraceXfer.h"

#include "Common/Snapshot.h"

#include <cstdlib>
#include <format>
#include <iostream>
#include <typeinfo>
#if !defined(_MSC_VER)
#include <cxxabi.h>
#endif

void TestMapCrcTraceXfer::setSection(std::string_view section) {
    this->section = section;
}

void TestMapCrcTraceXfer::xferSnapshot(Snapshot* snapshot) {
    if (snapshot == nullptr) {
        return;
    }
    const std::string outer = this->snapshot;
    this->snapshot = this->className(*snapshot);
    XferCRC::xferSnapshot(snapshot);
    this->snapshot = outer;
}

void TestMapCrcTraceXfer::xferImplementation(void* data, Int dataSize) {
    XferCRC::xferImplementation(data, dataSize);
    std::string bytes;
    const UnsignedByte* byte = static_cast<const UnsignedByte*>(data);
    for (Int index = 0; data != nullptr && index < dataSize && index < 64; ++index) {
        bytes += std::format("{:02X}", UnsignedInt(byte[index]));
    }
    std::cerr << std::format("TEST_MAP crc_trace n={:d} section={} snapshot={} size={:d} crc={:08X} bytes={}\n",
                             this->count++,
                             this->section.c_str(),
                             this->snapshot.empty() ? "-" : this->snapshot.c_str(),
                             dataSize,
                             getCRC(),
                             bytes.empty() ? "-" : bytes.c_str());
}

std::string TestMapCrcTraceXfer::className(const Snapshot& snapshot) const {
    const char* name = typeid(snapshot).name();
#if defined(_MSC_VER)
    std::string_view view(name);
    for (const std::string_view prefix: {std::string_view("class "), std::string_view("struct ")}) {
        if (view.substr(0, prefix.size()) == prefix) {
            view.remove_prefix(prefix.size());
        }
    }
    return std::string(view);
#else
    int status = 0;
    char* demangled = abi::__cxa_demangle(name, nullptr, nullptr, &status);
    std::string result = (status == 0 && demangled != nullptr) ? std::string(demangled) : std::string(name);
    std::free(demangled);
    return result;
#endif
}
