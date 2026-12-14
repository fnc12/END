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

#include "Common/LogicFramePartTimer.h"

#include "Common/LogicFrameProfiler.h"

LogicFramePartTimer::LogicFramePartTimer(LogicFrameProfiler& logicFrameProfiler, LogicFramePart logicFramePart) :
    logicFrameProfiler(logicFrameProfiler), logicFramePart(logicFramePart), on(logicFrameProfiler.isOn()) {
    if (this->on) {
        this->start = this->logicFrameProfiler.now();
    }
}

LogicFramePartTimer::~LogicFramePartTimer() {
    if (this->on) {
        this->logicFrameProfiler.addPart(this->logicFramePart, this->logicFrameProfiler.millisecondsSince(this->start));
    }
}
