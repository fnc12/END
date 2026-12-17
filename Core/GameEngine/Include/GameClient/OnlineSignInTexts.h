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

// GeneralsX @feature fnc12 09/12/2026 END online: the sign-in windows' words in English and Russian, chosen by the game's
// language like the other END strings (GUI:EndOnlineLobby). Buttons in capitals like EA's menu buttons; no long dashes
// (the owner's rule for END's text). Standalone: Tests/Catch2/online_sign_in_windows_tests.cpp checks every text.

#pragma once

#include "GameClient/OnlineSignInTextKey.h"

class OnlineSignInTexts {
  public:
    explicit OnlineSignInTexts(bool useRussian);

    const wchar_t* text(OnlineSignInTextKey key) const;

  private:
    bool russian;
};
