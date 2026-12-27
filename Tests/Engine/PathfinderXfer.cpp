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

#include "PathfinderXfer.h"

#include "Common/XferLoad.h"
#include "Common/XferSave.h"
#include "GameLogic/AIPathfind.h"

#include "TemporaryFile.h"

PathfinderXfer::PathfinderXfer(Pathfinder& pathfinder) : pathfinder(pathfinder) {}

void PathfinderXfer::save(const TemporaryFile& saveFile) {
    XferSave xferSave;
    xferSave.open(saveFile.path().c_str());
    this->pathfinder.xfer(&xferSave);
    xferSave.close();
}

void PathfinderXfer::load(const TemporaryFile& saveFile) {
    XferLoad xferLoad;
    xferLoad.open(saveFile.path().c_str());
    this->pathfinder.xfer(&xferLoad);
    xferLoad.close();
}

void PathfinderXfer::saveVersion2(const TemporaryFile& saveFile) const {
    XferSave xferSave;
    xferSave.open(saveFile.path().c_str());
    XferVersion version = 2;
    xferSave.xferVersion(&version, version);
    Int head = 0;
    Int queuedCount = 0;
    xferSave.xferInt(&head);
    xferSave.xferInt(&queuedCount);
    xferSave.close();
}
