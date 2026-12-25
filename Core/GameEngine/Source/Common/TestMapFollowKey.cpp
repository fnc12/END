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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/TestMapFollowKey.h"

#include "Common/MessageStream.h"
#include "Common/TestMapListParser.h"
#include "GameClient/CameraFollowContextImpl.h"

#include <cstdlib>
#include <format>
#include <iostream>
#include <string>

TestMapFollowKey::TestMapFollowKey(const AsciiString& follow, const TestMapListParser& testMapListParser) :
    follow(follow),
    testMapListParser(testMapListParser) {}

void TestMapFollowKey::press(UnsignedInt frame) {
    CameraFollowContextImpl cameraFollowContext;
    const ObjectID followedObjectId = cameraFollowContext.getFollowedObjectId();
    if (followedObjectId != this->printedFollowedObjectId) {
        this->printedFollowedObjectId = followedObjectId;
        std::cerr << std::format("TEST_MAP camera_follow frame={} object={}\n", frame, UnsignedInt(followedObjectId));
    }
    for (const std::string& followFrame: this->testMapListParser.items(this->follow.str())) {
        if (static_cast<UnsignedInt>(atoi(followFrame.c_str())) != frame) {
            continue;
        }
        TheMessageStream->appendMessage(GameMessage::MSG_META_TOGGLE_CAMERA_FOLLOW);
        std::cerr << std::format("TEST_MAP follow_key frame={}\n", frame);
    }
}
