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

// The game's side of the END triggers' sounds, music, camera and selection (see EndTriggerClientServicesImpl.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/EndTriggerClientServicesImpl.h"

#include "Common/AudioEventInfo.h"
#include "Common/AudioEventRTS.h"
#include "Common/AudioHandleSpecialValues.h"
#include "Common/GameAudio.h"
#include "Common/GlobalData.h"
#include "Common/MessageStream.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "GameClient/Drawable.h"
#include "GameClient/InGameUI.h"
#include "GameClient/View.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/ScriptEngine.h"
#include "GameLogic/TerrainLogic.h"

#include <iostream>

namespace {
    // The engine's string of a name.
    AsciiString asciiStringOf(std::string_view name) {
        return AsciiString(name.data(), static_cast<int>(name.size()));
    }

    // The audio manager's event info of that name, null when there is no audio manager or no such event.
    const AudioEventInfo* audioEventInfoOf(std::string_view eventName) {
        if (TheAudio == nullptr) {
            return nullptr;
        }
        return TheAudio->findAudioEventInfo(asciiStringOf(eventName));
    }
}

UnsignedInt EndTriggerClientServicesImpl::logicFrame() const {
    if (TheGameLogic == nullptr) {
        return 0;
    }
    return TheGameLogic->getFrame();
}

std::int32_t EndTriggerClientServicesImpl::localPlayerIndex() const {
    if (ThePlayerList == nullptr) {
        return -1;
    }
    if (const Player* localPlayer = ThePlayerList->getLocalPlayer()) {
        return localPlayer->getPlayerIndex();
    }
    return -1;
}

bool EndTriggerClientServicesImpl::hasSound(std::string_view soundName) const {
    const AudioEventInfo* audioEventInfo = audioEventInfoOf(soundName);
    return audioEventInfo != nullptr && audioEventInfo->m_soundType != AT_Music;
}

bool EndTriggerClientServicesImpl::hasMusicTrack(std::string_view trackName) const {
    const AudioEventInfo* audioEventInfo = audioEventInfoOf(trackName);
    return audioEventInfo != nullptr && audioEventInfo->m_soundType == AT_Music;
}

void EndTriggerClientServicesImpl::playSound(std::string_view soundName, const std::optional<Coord3D>& point) {
    // As EA's PLAY_SOUND_EFFECT and PLAY_SOUND_EFFECT_AT (ScriptActions::doPlaySoundEffect), but not logical audio:
    // only this computer plays it, so its random choices must not be the game logic's.
    if (point) {
        AudioEventRTS audioEvent(asciiStringOf(soundName), &*point);
        this->addForLocalPlayer(audioEvent);
    } else {
        AudioEventRTS audioEvent(asciiStringOf(soundName));
        this->addForLocalPlayer(audioEvent);
    }
}

void EndTriggerClientServicesImpl::stopMusic() {
    if (TheAudio != nullptr) {
        TheAudio->removeAudioEvent(AHSV_StopTheMusicFade);
    }
}

void EndTriggerClientServicesImpl::playMusicTrack(std::string_view trackName) {
    // As EA's MUSIC_SET_TRACK (ScriptActions::doMusicTrackChange) without a fade-in.
    AudioEventRTS audioEvent(asciiStringOf(trackName));
    this->addForLocalPlayer(audioEvent);
}

void EndTriggerClientServicesImpl::addForLocalPlayer(AudioEventRTS& audioEvent) const {
    if (TheAudio == nullptr) {
        return;
    }
    audioEvent.setPlayerIndex(this->localPlayerIndex());
    TheAudio->addAudioEvent(&audioEvent);
}

std::string EndTriggerClientServicesImpl::backgroundTrackName() const {
    if (TheScriptEngine == nullptr) {
        return std::string();
    }
    return TheScriptEngine->getCurrentTrackName().str();
}

Real EndTriggerClientServicesImpl::groundHeight(Real x, Real y) const {
    if (TheTerrainLogic == nullptr) {
        return 0.0f;
    }
    return TheTerrainLogic->getGroundHeight(x, y);
}

void EndTriggerClientServicesImpl::moveCamera(const Coord3D& destination,
                                              Int milliseconds,
                                              Real easeInMilliseconds,
                                              Real easeOutMilliseconds) {
    if (TheTacticalView == nullptr) {
        return;
    }
    // ScriptActions::doMoveCameraTo with no camera stutter.
    TheTacticalView->moveCameraTo(&destination, milliseconds, 0, true, easeInMilliseconds, easeOutMilliseconds);
}

bool EndTriggerClientServicesImpl::selectObject(std::int32_t objectValue) {
    if (TheGameLogic == nullptr || TheInGameUI == nullptr || TheMessageStream == nullptr) {
        return false;
    }
    Object* object = TheGameLogic->findObjectByID(static_cast<ObjectID>(objectValue));
    if (object == nullptr || !object->isSelectable()) {
        return false;
    }
    Drawable* drawable = object->getDrawable();
    if (drawable == nullptr) {
        return false;
    }
    // As a click on the object (SelectionXlat) and ScriptActions::doForceObjectSelection: the interface selects it
    // alone, and the player's selection message makes it his selection in the game logic, so his orders go to it.
    TheInGameUI->deselectAllDrawables();
    TheInGameUI->selectDrawable(drawable);
    GameMessage* selectionMessage = TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
    selectionMessage->appendBooleanArgument(true);
    selectionMessage->appendObjectIDArgument(object->getID());
    return true;
}

void EndTriggerClientServicesImpl::printTestLine(std::string_view line) {
    if (TheGlobalData != nullptr && TheGlobalData->m_commandLineData.testMapSettings.map.isNotEmpty()) {
        std::cerr << line;
    }
}
