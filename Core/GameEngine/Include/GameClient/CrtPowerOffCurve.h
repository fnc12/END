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

// The old TV's switch-off that closes the game (W3DDisplay::playCrtPowerOff, whatever way the player quits): the last
// picture collapses into a bright horizontal line, the line shrinks into the centre, a four-pointed star flares there
// and dissolves into black. This class is only the timing: for a moment since the start, how far each part has gone.
// Standalone (no engine types): Tests/Catch2/crt_power_off_tests.cpp.

#pragma once

#include "GameClient/CrtPowerOffFrame.h"

class CrtPowerOffCurve {
  public:
    // The whole switch-off: the picture, the line, the star.
    static constexpr float defaultDurationSeconds = 0.7f;

    // The line's height as a part of the screen's height, once the picture has collapsed.
    static constexpr float lineScale = 0.006f;

    // The star's largest size as a part of the screen's height.
    static constexpr float largestStarSize = 0.45f;

    // The picture's brightness when it has become the line.
    static constexpr float lineBrightness = 2.5f;

    explicit CrtPowerOffCurve(float durationSeconds);

    float durationSeconds() const;

    // The switch-off at that many seconds since its start; before the start the first frame, after the end the last
    // one (black: no picture, no star).
    CrtPowerOffFrame frameAt(float seconds) const;

    // True from the end on: the window may close.
    bool finishedAt(float seconds) const;

  private:
    float duration = defaultDurationSeconds;
};
