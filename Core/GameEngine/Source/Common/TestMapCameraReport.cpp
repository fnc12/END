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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/TestMapCameraReport.h"

#include "GameClient/View.h"

#include <cmath>
#include <format>
#include <iostream>

void TestMapCameraReport::print(UnsignedInt frame, const View* view) {
    if (view == nullptr) {
        return;
    }
    const Coord3D& position = view->getPosition();
    const Int tenthsX = static_cast<Int>(std::lround(position.x * 10.0f));
    const Int tenthsY = static_cast<Int>(std::lround(position.y * 10.0f));
    if (this->printed && tenthsX == this->printedTenthsX && tenthsY == this->printedTenthsY) {
        return;
    }
    this->printed = true;
    this->printedTenthsX = tenthsX;
    this->printedTenthsY = tenthsY;
    std::cerr << std::format("TEST_MAP camera frame={:d} x={:.1f} y={:.1f}\n", frame, position.x, position.y);
}
