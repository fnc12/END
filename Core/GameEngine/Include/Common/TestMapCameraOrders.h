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

#include "Common/AsciiString.h"

class TestMapListParser;

// -testMapLookAt <name,frame[,dx,dy,zoom];...> and -testMapCameraAt <x,y,frame[,zoom];...> (Common/TestMap.h): at
// those frames the camera centred on a named object or a point of the map, for screenshots of a windowed test game.
class TestMapCameraOrders {
  public:
    TestMapCameraOrders(const AsciiString& lookAt,
                        const AsciiString& cameraAt,
                        const TestMapListParser& testMapListParser);

    // -testMapLookAt: the camera moves of this frame to an object.
    void lookAtObjects(UnsignedInt frame) const;

    // -testMapCameraAt: the camera moves of this frame to a point.
    void moveCamera(UnsignedInt frame) const;

  private:
    AsciiString lookAt;
    AsciiString cameraAt;
    const TestMapListParser& testMapListParser;
};
