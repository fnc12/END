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

#include <cstdint>
#include <string>

namespace etg {

    // A run that waits as a save game keeps it (the record suspended_run): its trigger by name, its wait by the line
    // path of the wait (actions/2/then/0), which stays the same when the same trigger set is compiled by another
    // build, the logic frame it resumes at and the responses of its event.
    struct SavedSuspendedRun {
        std::string triggerName;
        std::string linePath;
        std::uint32_t resumeFrame = 0;
        EventResponses eventResponses;

        bool operator==(const SavedSuspendedRun&) const = default;
    };
}
