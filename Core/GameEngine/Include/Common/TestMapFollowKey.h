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
#include "Common/GameType.h"

class TestMapListParser;

// -testMapFollow <frame;...> (Common/TestMap.h): the key F pressed (down at the frame, up at the next one) as the
// keyboard gives it to the message stream, so its binding and the command bar's hotkeys decide what it does; the
// followed object as the follow itself reads it (CameraFollowContextImpl) and the selection, printed whenever they
// change.
class TestMapFollowKey {
  public:
    TestMapFollowKey(const AsciiString& follow, const TestMapListParser& testMapListParser);

    // The follow key pressed at this frame, and the followed object when it changed.
    void press(UnsignedInt frame);

  private:
    // A raw key message of F with this state (KEY_STATE_DOWN or KEY_STATE_UP).
    void appendKey(Int keyState) const;

    AsciiString follow;
    const TestMapListParser& testMapListParser;
    // The followed object last printed.
    ObjectID printedFollowedObjectId = INVALID_ID;
    // The selection last printed: its first object and its size.
    ObjectID printedSelectedObjectId = INVALID_ID;
    Int printedSelectedCount = 0;
    // F was pressed at the last frame: it goes up at this one.
    bool keyIsDown = false;
};
