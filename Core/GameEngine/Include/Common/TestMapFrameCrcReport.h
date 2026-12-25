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
#include "Common/TestMapLogicCrcSection.h"

#include <string_view>

class XferCRC;

// -testMapCrcLog <first>-<last> and -testMapCrcTrace <frame> (Common/TestMap.h): after a logic frame, the logic CRC
// and its parts, each object's CRC, and the trace of every value the CRC reads. Read only.
class TestMapFrameCrcReport {
  public:
    // The settings' -testMapCrcLog range and -testMapCrcTrace frame (0: none).
    TestMapFrameCrcReport(const AsciiString& crcLog, Int crcTraceFrame);

    // After a logic frame: -testMapCrcLog's and -testMapCrcTrace's lines.
    void print() const;

    // -testMapCrcLog <first>-<last>: whether this frame is in the range.
    Bool isCrcLogFrame(UnsignedInt frame) const;

    std::string_view sectionName(TestMapLogicCrcSection section) const;

  private:
    void xferSection(XferCRC& xferCRC, TestMapLogicCrcSection section) const;

    AsciiString crcLog;
    Int crcTraceFrame = 0;
};
