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

#include <cstdint>

namespace etg {

    // wait(seconds): suspends the run (END-SANDWORM-PLAN.md 5.5). r[seconds] is the wait's fixed number of seconds;
    // above 0 the run waits Arithmetic::waitFrames of it and resumes at the next instruction, the next line (a wait is
    // a statement, so no register holds anything there), otherwise it fails with out_of_range.
    struct Suspend {
        std::uint32_t secondsRegister = 0;

        bool operator==(const Suspend&) const = default;
    };
}
