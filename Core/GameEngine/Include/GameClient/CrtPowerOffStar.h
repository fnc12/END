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

// The four-pointed star that flares where the old TV's line shrinks to a point (GameClient/CrtPowerOffCurve.h): white,
// brightest in the centre, with four thin rays along the axes. Its edges between the rays are hyperbolas: the
// brightness falls with |x * y|, and the lines of the same |x * y| are hyperbolas around the axes. W3DCrtPowerOffEffect
// draws it into a texture once and adds it over the screen. Standalone (no engine types):
// Tests/Catch2/crt_power_off_tests.cpp.

#pragma once

class CrtPowerOffStar {
  public:
    // The brightness from 0 to 1 at a point of the star's square, x and y from -1 to 1 (the centre is 0, 0): 1 in the
    // centre, falling along each ray to 0 at the square's edge, and fast away from the rays.
    float intensityAt(float x, float y) const;
};
