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

#include "Common/AsciiString.h"

#include <string>

class Object;
#include <vector>

// -testMapRallyPoint <name,x,y,frame> (Common/TestMap.h): at that frame the rally point of the named object set as a
// click on the ground sets it, and after the last frame where it is. <name,target,frame>: set on the named building as
// the Set Rally Point button's click on it sets it (RallyPointTargetRule), and after the last frame whether it still is.
class TestMapRallyPoint {
  public:
    explicit TestMapRallyPoint(const AsciiString& rallyPoint);

    // Whether -testMapRallyPoint is given.
    bool isRequested() const;

    // "name,x,y,frame" or "name,target,frame": its parts.
    std::vector<std::string> fields() const;

    // The frame it is set at: the last part (0 when the setting is neither four nor three parts).
    UnsignedInt frame() const;

    // The message a click on the ground (on the building) sends.
    void send() const;

    // "TEST_MAP rally_point ...": where the object's rally point is (and whether it is on the building).
    void print() const;

  private:
    // The named object of a part (null when there is none).
    Object* objectNamed(const std::string& name) const;

    AsciiString rallyPoint;
};
