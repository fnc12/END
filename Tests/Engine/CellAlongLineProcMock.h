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

#include <variant>
#include <vector>

// The callback of a walk along a line of cells (Pathfinder::CellAlongLineProc, or a callable that forwards to it):
// records every cell it is given in `calls` and answers with `results` in order (0, go on, once they run out).
class CellAlongLineProcMock {
  public:
    struct VisitCellCall {
        Pathfinder* pathfinder = nullptr;
        PathfindCell* from = nullptr;
        PathfindCell* to = nullptr;
        Int toX = 0;
        Int toY = 0;

        bool operator==(const VisitCellCall&) const = default;
    };

    using Call = std::variant<VisitCellCall>;

    std::vector<Call> calls;

    // The answer of each call in turn; a call past the end answers 0.
    std::vector<Int> results;

    Int visitCell(Pathfinder* pathfinder, PathfindCell* from, PathfindCell* to, Int toX, Int toY);

    // A CellAlongLineProc: userData is the CellAlongLineProcMock.
    static Int visitCellCallback(Pathfinder* pathfinder,
                                 PathfindCell* from,
                                 PathfindCell* to,
                                 Int toX,
                                 Int toY,
                                 void* userData);
};
