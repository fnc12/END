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

// The parts of the logic CRC in GameLogic::getCRC's order, each into its own XferCRC: what -testMapCrcLog prints
// and -testMapCrcTrace traces (Common/TestMapFrameCrcReport.h).
#include <cstdint>

enum class TestMapLogicCrcSection : std::uint8_t {
    objects,
    seed,
    partition,
    players,
    ai,
    endTriggers,
    count,
};
