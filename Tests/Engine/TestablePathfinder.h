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

#include "GameLogic/AIPathfind.h"

class SyntheticPathfindGrid;

// A real Pathfinder whose cell grid is the given synthetic grid (its ground layer), so the pathfinder's own getCell and
// worldToCell read it. No map is loaded: nothing is classified and no zone exists. The grid must outlive it.
class TestablePathfinder final : public Pathfinder {
  public:
    explicit TestablePathfinder(SyntheticPathfindGrid& syntheticPathfindGrid);
    ~TestablePathfinder();

    TestablePathfinder(const TestablePathfinder&) = delete;
    TestablePathfinder& operator=(const TestablePathfinder&) = delete;
};
