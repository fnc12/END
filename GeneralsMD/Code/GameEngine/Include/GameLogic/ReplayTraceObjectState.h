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

#pragma once

// GeneralsX @feature fnc12 03/12/2026 What the replay trace knows of an object (GameLogic/ReplayTrace.h).
enum class ReplayTraceObjectState : unsigned char {
    // Not seen (created before the trace started, or not an object of this game).
    unknown,
    // Created in this frame; its "new" line is written at its first mention or at the end of the frame.
    pending,
    // Not traced (a projectile without -replayTraceAll).
    skipped,
    // Its "new" line is written.
    introduced,
    // Its "die" line is written.
    dead
};
