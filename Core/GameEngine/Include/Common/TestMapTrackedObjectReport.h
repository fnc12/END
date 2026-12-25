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

// -testMapTrackObjects <frames> with -testMapListObjects (Common/TestMap.h): every that many logic frames, each object
// of the listed templates in one short line, "TEST_MAP track_object ...": where it went during the game. Read only.
class TestMapTrackedObjectReport {
  public:
    TestMapTrackedObjectReport(const AsciiString& listObjects, const TestMapListParser& testMapListParser);

    // Where each listed object is at this frame.
    void print(UnsignedInt frame) const;

  private:
    AsciiString listObjects;
    const TestMapListParser& testMapListParser;
};
