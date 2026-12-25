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

#include "Common/XferCRC.h"

#include <string>
#include <string_view>

// -testMapCrcTrace (Common/TestMap.h): an XferCRC that also prints every value it adds, with the
// snapshot (by its class) and the part of the logic CRC it belongs to. Two platforms' traces of the same frame are
// diffed line by line: the first different line is the field that parts them. Read only, as XferCRC is.
class TestMapCrcTraceXfer : public XferCRC {
  public:
    void setSection(std::string_view section);

    void xferSnapshot(Snapshot* snapshot) override;

    // The class of a snapshot by the same name on every compiler ("Object", not "class Object" or "6Object").
    std::string className(const Snapshot& snapshot) const;

  protected:
    void xferImplementation(void* data, Int dataSize) override;

  private:
    std::string section = "-";
    std::string snapshot;
    UnsignedInt count = 0;
};
