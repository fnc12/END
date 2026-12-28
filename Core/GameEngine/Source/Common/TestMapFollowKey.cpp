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

#include "Common/TestMapFollowKey.h"

#include "Common/MessageStream.h"
#include "Common/TestMapListParser.h"
#include "GameClient/CameraFollowContextImpl.h"
#include "GameClient/InGameUI.h"
#include "GameClient/KeyDefs.h"

#include <cstdlib>
#include <format>
#include <iostream>
#include <string>

TestMapFollowKey::TestMapFollowKey(const AsciiString& follow, const TestMapListParser& testMapListParser) :
    follow(follow), testMapListParser(testMapListParser) {}

void TestMapFollowKey::press(UnsignedInt frame) {
    CameraFollowContextImpl cameraFollowContext;
    const ObjectID followedObjectId = cameraFollowContext.getFollowedObjectId();
    if (followedObjectId != this->printedFollowedObjectId) {
        this->printedFollowedObjectId = followedObjectId;
        std::cerr << std::format("TEST_MAP camera_follow frame={} object={}\n", frame, UnsignedInt(followedObjectId));
    }
    const ObjectID selectedObjectId = cameraFollowContext.getFirstSelectedObjectId();
    const Int selectedCount = TheInGameUI->getSelectCount();
    if (selectedObjectId != this->printedSelectedObjectId || selectedCount != this->printedSelectedCount) {
        this->printedSelectedObjectId = selectedObjectId;
        this->printedSelectedCount = selectedCount;
        std::cerr << std::format("TEST_MAP follow_selection frame={} count={} first={}\n",
                                 frame,
                                 selectedCount,
                                 UnsignedInt(selectedObjectId));
    }
    if (this->keyIsDown) {
        this->keyIsDown = false;
        this->appendKey(KEY_STATE_UP);
    }
    for (const std::string& followFrame: this->testMapListParser.items(this->follow.str())) {
        if (static_cast<UnsignedInt>(atoi(followFrame.c_str())) != frame) {
            continue;
        }
        this->keyIsDown = true;
        this->appendKey(KEY_STATE_DOWN);
        std::cerr << std::format("TEST_MAP follow_key frame={}\n", frame);
    }
}

void TestMapFollowKey::appendKey(Int keyState) const {
    // As the keyboard gives a key (Keyboard::createStreamMessages): the whole way of a pressed F, through the
    // window system, its binding (MetaEventTranslator) and the command bar's hotkeys (HotKeyTranslator).
    GameMessage::Type keyMessageType = GameMessage::MSG_RAW_KEY_UP;
    if (keyState == KEY_STATE_DOWN) {
        keyMessageType = GameMessage::MSG_RAW_KEY_DOWN;
    }
    GameMessage* keyMessage = TheMessageStream->appendMessage(keyMessageType);
    keyMessage->appendIntegerArgument(KEY_F);
    keyMessage->appendIntegerArgument(keyState);
}
