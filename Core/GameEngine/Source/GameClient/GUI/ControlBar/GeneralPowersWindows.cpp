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

#include "GameClient/GeneralPowersWindows.h"

#include "GameClient/GameWindow.h"

GeneralPowersWindows::GeneralPowersWindows(GameWindow* generalButtonWindow,
                                           GameWindow* experienceBarWindow,
                                           GameWindow* experienceBarFrameWindow) :
    generalButtonWindow(generalButtonWindow), experienceBarWindow(experienceBarWindow),
    experienceBarFrameWindow(experienceBarFrameWindow) {}

void GeneralPowersWindows::showForPlayer(bool generalPowersOff) {
    if (generalPowersOff) {
        this->hideAll();
        return;
    }
    if (this->generalButtonWindow != nullptr) {
        this->generalButtonWindow->winHide(false);
        this->generalButtonWindow->winEnable(true);
    }
    this->showExperienceBar();
}

void GeneralPowersWindows::showForObserver(bool generalPowersOff) {
    if (generalPowersOff) {
        this->hideAll();
        return;
    }
    if (this->generalButtonWindow != nullptr) {
        this->generalButtonWindow->winHide(false);
        this->generalButtonWindow->winEnable(false);
    }
    this->showExperienceBar();
}

void GeneralPowersWindows::hideAll() {
    for (GameWindow* window: {this->generalButtonWindow, this->experienceBarWindow, this->experienceBarFrameWindow}) {
        if (window != nullptr) {
            window->winHide(true);
        }
    }
}

void GeneralPowersWindows::showExperienceBar() {
    for (GameWindow* window: {this->experienceBarWindow, this->experienceBarFrameWindow}) {
        if (window != nullptr) {
            window->winHide(false);
        }
    }
}
