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

#include "Lib/BaseType.h"

class View;

// -testMapCamera (Common/TestMap.h): whenever it changes, the point the local player's camera looks at (the centre of
// the screen on the ground, View::getPosition), "TEST_MAP camera frame=... x=... y=...". The camera is the client's:
// nothing of it reaches the logic or its CRC.
class TestMapCameraReport {
  public:
    // The point the view looks at in this frame, when it moved since the last line (none without a view).
    void print(UnsignedInt frame, const View* view);

  private:
    // Whether a line was printed, and its point (world units, to a tenth).
    bool printed = false;
    Int printedTenthsX = 0;
    Int printedTenthsY = 0;
};
