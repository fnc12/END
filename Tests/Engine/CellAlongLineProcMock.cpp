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

#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "CellAlongLineProcMock.h"

Int CellAlongLineProcMock::visitCell(Pathfinder* pathfinder, PathfindCell* from, PathfindCell* to, Int toX, Int toY) {
    const size_t callIndex = this->calls.size();
    this->calls.push_back(VisitCellCall{pathfinder, from, to, toX, toY});
    if (callIndex < this->results.size()) {
        return this->results.at(callIndex);
    }
    return 0;
}

Int CellAlongLineProcMock::visitCellCallback(Pathfinder* pathfinder,
                                             PathfindCell* from,
                                             PathfindCell* to,
                                             Int toX,
                                             Int toY,
                                             void* userData) {
    CellAlongLineProcMock& cellAlongLineProcMock = *static_cast<CellAlongLineProcMock*>(userData);
    return cellAlongLineProcMock.visitCell(pathfinder, from, to, toX, toY);
}
