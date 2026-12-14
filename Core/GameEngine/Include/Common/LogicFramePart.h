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

/// The parts of a logic frame that -logicProfile times (GameLogic::update, AI::update).
enum class LogicFramePart {
    Scripts,
    Terrain,
    Crc,
    Recorder,
    Commands,
    ObjectUpdates,
    PathQueue,
    Players,
    Production,
    Partition,
    DestroyList,
    Stores,
    DisabledObjects,
    Count
};
