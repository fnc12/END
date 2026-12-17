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

// GeneralsX @feature fnc12 07/12/2026 A timed phase of the frame hitch log (see FrameHitchScope.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/FrameHitchScope.h"

#include "Common/FrameHitchLog.h"

FrameHitchScope::FrameHitchScope(FrameHitchLog& frameHitchLog, std::string_view phase) :
    frameHitchLog(frameHitchLog), active(frameHitchLog.isTimingThisThread()) {
    if (this->active) {
        this->previousPhase = frameHitchLog.enterPhase(phase);
    }
}

FrameHitchScope::~FrameHitchScope() {
    if (this->active) {
        this->frameHitchLog.leavePhase(this->previousPhase);
    }
}
