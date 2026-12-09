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

// GeneralsX @feature fnc12 09/12/2026 The text of END's own main menu buttons. They stand next to EA's buttons, whose
// labels are all capitals (NETWORK, BACK), so they are in capitals too: the owner's playtest of 09/12/2026 found
// "Online Lobby" next to NETWORK. GameTextManager::fetch returns these for their labels (GUI:EndOnlineLobby).
// Standalone (no engine types): Tests/Catch2/end_menu_text_tests.cpp.

#pragma once

#include <string_view>

class EndMenuText
{
public:
	// GUI:EndOnlineLobby, the main menu's button to END online (and the title of its dialogs).
	std::wstring_view onlineLobby(bool russian) const;

	// No lower case letter, Latin or Cyrillic: how EA writes its menu buttons.
	bool isMenuCase(std::wstring_view text) const;

	// The text has Cyrillic letters. EA's own text in Russian (a Russian CSF such as 00RussianZH.big over an English
	// install, whose registry language stays "english") tells END's buttons to be in Russian too.
	bool isRussianText(std::wstring_view text) const;
};
