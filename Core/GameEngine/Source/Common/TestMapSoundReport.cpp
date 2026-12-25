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

#include "Common/TestMapSoundReport.h"

#include "Common/AudioEventRTS.h"
#include "Common/GameAudio.h"

TestMapSoundReport::TestMapSoundReport(const AudioEventRTS* audioEvent) {
    if (audioEvent != nullptr) {
        this->eventName = audioEvent->getEventName();
    }
}

std::string_view TestMapSoundReport::name() const {
    return this->eventName.isEmpty() ? std::string_view("-") : std::string_view(this->eventName.str());
}

std::string_view TestMapSoundReport::known() const {
    const Bool isKnown = TheAudio != nullptr && this->eventName.isNotEmpty() &&
                         TheAudio->findAudioEventInfo(this->eventName) != nullptr;
    return isKnown ? std::string_view("yes") : std::string_view("no");
}
