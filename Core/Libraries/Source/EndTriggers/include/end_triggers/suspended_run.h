/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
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

#pragma once

#include "event_responses.h"

#include <cstddef>
#include <cstdint>

namespace etg {

    // A run that waits (wait(seconds), END-SANDWORM-PLAN.md 5.5): its trigger, the place after its wait (the
    // instruction that follows the Suspend), the logic frame it resumes at and the responses of the event that started
    // it. Nothing else: it waits at a statement boundary, where no register holds anything.
    struct SuspendedRun {
        std::uint32_t triggerIndex = 0;
        std::uint32_t resumeInstruction = 0;
        std::uint32_t resumeFrame = 0;
        EventResponses eventResponses;

        bool operator==(const SuspendedRun&) const = default;
    };

    // How many runs may wait at once in a game (a technical limit, not a number of the map's design): a wait beyond it
    // fails its run with too_many_waits.
    inline constexpr std::size_t maximumSuspendedRuns = 4096;
}
