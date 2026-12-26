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

#include "Common/ProcessMemory.h"

#if defined(__APPLE__)
#include <mach/mach.h>
#elif defined(__linux__)
#include <array>
#include <cstdio>
#include <string_view>
#endif

namespace {
    constexpr long long bytesPerMegabyte = 1024 * 1024;

#if defined(__linux__)
    // A "<name>: <n> kB" line of /proc/self/status (VmRSS, VmHWM), in megabytes.
    int statusMegabytes(std::string_view name) {
        FILE* file = std::fopen("/proc/self/status", "r");
        if (file == nullptr) {
            return -1;
        }
        std::array<char, 256> line;
        long long kilobytes = -1;
        while (std::fgets(line.data(), static_cast<int>(line.size()), file) != nullptr) {
            const std::string_view text(line.data());
            if (text.size() > name.size() && text.substr(0, name.size()) == name && text.at(name.size()) == ':') {
                std::sscanf(line.data() + name.size() + 1, "%lld", &kilobytes);
                break;
            }
        }
        std::fclose(file);
        return kilobytes < 0 ? -1 : static_cast<int>(kilobytes * 1024 / bytesPerMegabyte);
    }
#elif defined(__APPLE__)
    bool basicInfo(mach_task_basic_info& info) {
        mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
        return task_info(mach_task_self(), MACH_TASK_BASIC_INFO, reinterpret_cast<task_info_t>(&info), &count) ==
               KERN_SUCCESS;
    }
#endif
}

int ProcessMemory::residentMegabytes() const {
#if defined(__linux__)
    return statusMegabytes("VmRSS");
#elif defined(__APPLE__)
    mach_task_basic_info info;
    return basicInfo(info) ? static_cast<int>(info.resident_size / bytesPerMegabyte) : -1;
#else
    return -1;
#endif
}

int ProcessMemory::peakResidentMegabytes() const {
#if defined(__linux__)
    return statusMegabytes("VmHWM");
#elif defined(__APPLE__)
    mach_task_basic_info info;
    return basicInfo(info) ? static_cast<int>(info.resident_size_max / bytesPerMegabyte) : -1;
#else
    return -1;
#endif
}
