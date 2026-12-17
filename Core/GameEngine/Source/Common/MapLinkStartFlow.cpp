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

// GeneralsX @feature fnc12 10/12/2026 Map links: a link that starts the game skips the intro and the main menu
// (Common/MapLinkStartFlow.h).

#include "Common/MapLinkStartFlow.h"

void MapLinkStartFlow::linkArrived() {
    if (!this->mainMenuWasShown) {
        this->coldLinkWaiting = true;
    }
}

void MapLinkStartFlow::mainMenuShown() {
    if (!this->coldLinkWaiting) {
        this->mainMenuWasShown = true;
    }
}

void MapLinkStartFlow::linkFinished() {
    this->coldLinkWaiting = false;
    this->mainMenuWasShown = true;
}

bool MapLinkStartFlow::skipsIntro() const {
    return this->coldLinkWaiting;
}

bool MapLinkStartFlow::hidesMainMenu() const {
    return this->coldLinkWaiting;
}
