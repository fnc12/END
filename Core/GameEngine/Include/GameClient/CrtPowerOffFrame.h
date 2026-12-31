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

// One moment of the old TV's switch-off that closes the game (GameClient/CrtPowerOffCurve.h): how the last picture is
// squeezed towards the centre of the screen and how bright the star in the centre is. Sizes are parts of the screen.

#pragma once

struct CrtPowerOffFrame {
    // The picture's height: 1 is the whole screen, then down to a thin line, 0 once the picture is gone.
    float verticalScale = 1.0f;

    // The picture's width: 1 is the whole screen, 0 once the line has shrunk into the centre.
    float horizontalScale = 1.0f;

    // The picture's colours multiplied: 1 as it was, more while the beam squeezes it into the line.
    float brightness = 1.0f;

    // White added over the picture, 0 to 1: the line glows white rather than in the picture's colours.
    float whiteness = 0.0f;

    // The four-pointed star in the centre: its size as a part of the screen's height, and its opacity from 0 to 1.
    float starSize = 0.0f;
    float starOpacity = 0.0f;
};
