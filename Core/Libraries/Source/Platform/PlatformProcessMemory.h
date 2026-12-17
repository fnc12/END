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

// GeneralsX @feature fnc12 07/12/2026 What the game process holds in memory, for tests that watch it over many
// map loads (Common/CampaignTest.h). The 32-bit Windows build has only 2 GB of address space (4 GB with
// /LARGEADDRESSAWARE on a 64-bit Windows), and a big allocation fails when no free block is large enough,
// even with memory to spare in total: largestFreeBlockBytes says how close it is.
//   virtualBytes           the address space the process uses (reserved and committed); macOS and Linux: the
//                          virtual size the system reports (on macOS that includes the shared system regions)
//   residentBytes          the memory in RAM (Windows: the working set)
//   largestFreeBlockBytes  the largest free block of the address space (Windows only, 0 elsewhere)

#pragma once

#include <cstdint>

#if defined(_WIN32)
#include <windows.h>
#include <psapi.h>
#elif defined(__APPLE__)
#include <mach/mach.h>
#else
#include <cstdio>
#include <unistd.h>
#endif

namespace Platform {

    struct ProcessMemory {
        std::uint64_t virtualBytes = 0;
        std::uint64_t residentBytes = 0;
        std::uint64_t largestFreeBlockBytes = 0;
    };

    inline ProcessMemory GetProcessMemory() {
        ProcessMemory processMemory;
#if defined(_WIN32)
        SYSTEM_INFO systemInfo;
        GetSystemInfo(&systemInfo);
        const char* address = static_cast<const char*>(systemInfo.lpMinimumApplicationAddress);
        const char* end = static_cast<const char*>(systemInfo.lpMaximumApplicationAddress);
        MEMORY_BASIC_INFORMATION memoryInformation;
        while (address < end &&
               VirtualQuery(address, &memoryInformation, sizeof(memoryInformation)) == sizeof(memoryInformation)) {
            if (memoryInformation.State == MEM_FREE) {
                if (memoryInformation.RegionSize > processMemory.largestFreeBlockBytes) {
                    processMemory.largestFreeBlockBytes = memoryInformation.RegionSize;
                }
            } else {
                processMemory.virtualBytes += memoryInformation.RegionSize;
            }
            address = static_cast<const char*>(memoryInformation.BaseAddress) + memoryInformation.RegionSize;
        }
        PROCESS_MEMORY_COUNTERS counters;
        if (K32GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters))) {
            processMemory.residentBytes = counters.WorkingSetSize;
        }
#elif defined(__APPLE__)
        mach_task_basic_info_data_t info;
        mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
        if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, reinterpret_cast<task_info_t>(&info), &count) ==
            KERN_SUCCESS) {
            processMemory.virtualBytes = info.virtual_size;
            processMemory.residentBytes = info.resident_size;
        }
#else
        std::FILE* statm = std::fopen("/proc/self/statm", "r");
        if (statm != nullptr) {
            unsigned long long sizePages = 0;
            unsigned long long residentPages = 0;
            if (std::fscanf(statm, "%llu %llu", &sizePages, &residentPages) == 2) {
                const std::uint64_t pageBytes = static_cast<std::uint64_t>(sysconf(_SC_PAGESIZE));
                processMemory.virtualBytes = sizePages * pageBytes;
                processMemory.residentBytes = residentPages * pageBytes;
            }
            std::fclose(statm);
        }
#endif
        return processMemory;
    }

}  // namespace Platform
