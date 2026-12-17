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

#include <string_view>

class FrameHitchLog;

// GeneralsX @feature fnc12 07/12/2026 Charges the time of a block of the main loop to a named phase of the frame
// hitch log (Common/FrameHitchLog.h). Phases nest: the time of an inner scope is not counted in the outer one, so a
// hitch line says which part itself took the time. The name must outlive the frame (a string literal, a
// subsystem's name). When the log is off this costs one bool check.
class FrameHitchScope {
  public:
    FrameHitchScope(FrameHitchLog& frameHitchLog, std::string_view phase);

    ~FrameHitchScope();

    FrameHitchScope(const FrameHitchScope&) = delete;

    FrameHitchScope& operator=(const FrameHitchScope&) = delete;

  private:
    FrameHitchLog& frameHitchLog;
    std::string_view previousPhase;
    bool active;
};
