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

class GameWindow;

// The control bar's windows of the general's powers (ControlBar.wnd): the general's button (the star next to the
// money; a click or its hotkey opens the general's powers window) and the rank bar beside it (GeneralsExp, its fill,
// and ExpBarForeground, its frame). A window the control bar's .wnd lacks is null and left alone.
// A map whose rule takes the general's powers away (general_powers = off, GameLogic::areGeneralPowersOff) hides them
// all: nobody has a general's point or a rank above 1 there, so there is nothing to open or to show. A hidden button
// takes no hotkey either (HotKeyManager::executeHotKey skips a hidden window).
class GeneralPowersWindows {
  public:
    GeneralPowersWindows(GameWindow* generalButtonWindow,
                         GameWindow* experienceBarWindow,
                         GameWindow* experienceBarFrameWindow);

    // For the player who plays: the button shown and enabled and the rank bar shown, or all hidden when the general's
    // powers are off.
    void showForPlayer(bool generalPowersOff);

    // For an observer: the button shown but disabled and the rank bar shown, or all hidden when the general's powers
    // are off.
    void showForObserver(bool generalPowersOff);

  private:
    void hideAll();
    void showExperienceBar();

    GameWindow* generalButtonWindow = nullptr;
    GameWindow* experienceBarWindow = nullptr;
    GameWindow* experienceBarFrameWindow = nullptr;
};
