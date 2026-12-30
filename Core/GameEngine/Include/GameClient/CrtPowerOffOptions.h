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

// The command line's word on the old TV's switch-off that closes the game (GameClient/CrtPowerOffCurve.h), kept in
// GlobalData: -noCrtPowerOff switches it off, -crtPowerOffMilliseconds <ms> sets its length (the window check plays it
// slowly to photograph its frames).

#pragma once

#include "GameClient/CrtPowerOffCurve.h"

struct CrtPowerOffOptions {
    bool enabled = true;

    int durationMilliseconds = static_cast<int>(CrtPowerOffCurve::defaultDurationSeconds * 1000.0f);
};
