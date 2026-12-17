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

// GeneralsX @feature fnc12 13/12/2026 How much memory this process holds, for the headless test lines
// ("LAN_TEST memory ...", Common/LanTest.h): what a bot host of the pool costs in its lobby and in a game.

#pragma once

class ProcessMemory {
  public:
    // The resident memory now and its peak so far, in megabytes; -1 where the system does not tell (Windows).
    int residentMegabytes() const;
    int peakResidentMegabytes() const;
};
