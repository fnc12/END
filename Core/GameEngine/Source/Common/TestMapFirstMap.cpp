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

#include "Common/TestMapFirstMap.h"

#include "Common/GameEngine.h"
#include "Common/GlobalData.h"
#include "Common/MessageStream.h"
#include "GameClient/GameClient.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"

#include <format>
#include <iostream>

TestMapFirstMap::TestMapFirstMap(const AsciiString& mapPath) : mapPath(mapPath) {}

Bool TestMapFirstMap::play() const {
    TheWritableGlobalData->m_pendingFile = this->mapPath;
    // The new shell game, straight to the command list (the message stream is not processed headless).
    GameMessage* newGameMessage = newInstance(GameMessage)(GameMessage::MSG_NEW_GAME);
    newGameMessage->appendIntegerArgument(GAME_SHELL);
    newGameMessage->appendIntegerArgument(DIFFICULTY_NORMAL);
    newGameMessage->appendIntegerArgument(0);
    TheCommandList->appendMessage(newGameMessage);
    for (Int i = 0; i < 10 && TheGameLogic->getFrame() < 2 && !TheGameEngine->getQuitting(); ++i) {
        TheGameClient->updateHeadless();
        TheMessageStream->propagateMessages();
        TheGameLogic->UPDATE();
    }
    if (!TheGameLogic->isInGame() || TheGameLogic->getFrame() < 2) {
        std::cerr << std::format("TEST_MAP error: the first map '{}' did not start\n", this->mapPath.str());
        return FALSE;
    }
    Int objects = 0;
    for (Object* object = TheGameLogic->getFirstObject(); object; object = object->getNextObject()) {
        ++objects;
    }
    std::cerr << std::format("TEST_MAP first_map map='{}' frames={} objects={}\n",
                             this->mapPath.str(),
                             TheGameLogic->getFrame(),
                             objects);
    TheGameLogic->clearGameData(FALSE);
    return TRUE;
}
