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

// The engine's CinematicScene (GameClient/CinematicSceneImpl.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameClient/CinematicSceneImpl.h"

#include "Common/AudioAffect.h"
#include "Common/GameAudio.h"
#include "GameClient/InGameUI.h"
#include "GameLogic/GameLogic.h"
#include "GameNetwork/NetworkDefs.h"

bool CinematicSceneImpl::isPlaying() const {
    if (TheGameLogic == nullptr || TheInGameUI == nullptr || TheNetwork != nullptr) {
        return false;
    }
    // A campaign mission or a Generals' Challenge; a replay, the shell's map and a skirmish are other game modes.
    if (!TheGameLogic->isInGame() || !TheGameLogic->isInSinglePlayerGame()) {
        return false;
    }
    // A paused game turns the input off too (GameLogic::setGamePaused): that is no cinematic.
    return !TheGameLogic->isGamePaused() && !TheInGameUI->getInputEnabled();
}

void CinematicSceneImpl::stopSpeech() {
    if (TheAudio != nullptr) {
        TheAudio->stopAudio(AudioAffect_Speech);
    }
}
