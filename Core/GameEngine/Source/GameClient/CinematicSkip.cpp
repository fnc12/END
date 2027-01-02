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

// Esc skips the cinematic of a campaign mission (GameClient/CinematicSkip.h).

#include "GameClient/CinematicSkip.h"

#include "GameClient/CinematicScene.h"

CinematicSkip::CinematicSkip(CinematicScene& cinematicScene) : cinematicScene(cinematicScene) {}

bool CinematicSkip::skip() {
    if (this->skipping || !this->cinematicScene.isPlaying()) {
        return false;
    }
    this->skipping = true;
    this->cinematicScene.stopSpeech();
    return true;
}

void CinematicSkip::update() {
    if (!this->skipping) {
        return;
    }
    if (!this->cinematicScene.isPlaying()) {
        // The speech the mission starts with the input back (the objectives) plays.
        this->skipping = false;
        return;
    }
    this->cinematicScene.stopSpeech();
}

bool CinematicSkip::isSkipping() const {
    return this->skipping;
}
