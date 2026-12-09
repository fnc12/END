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

// GeneralsX @feature fnc12 08/12/2026 What Esc (MSG_META_OPTIONS) acts on in a game: the topmost thing first. An open
// pause menu is closed; otherwise the first open window over the game (the player list Tab opens, the General's Powers
// window, ...) is closed; only with none of them open does Esc open the pause menu. These windows do not take the
// keyboard focus, so their own Esc handlers never see the key: Esc reaches CommandTranslator as MSG_META_OPTIONS.
// The owner's playtest of 08/12/2026: Esc on the Tab player list opened the pause menu over it.
// GeneralsX @feature fnc12 09/12/2026 In the shell, Esc presses the Back (or Cancel) button of the screen on top
// (shellBackButton). EA wrote an Esc handler for each shell screen by hand and the main menu has none, so Esc did
// nothing on its submenus (the owner's playtest of 09/12/2026: Esc on MULTIPLAYER). The engine side, which finds
// the buttons and presses the chosen one: GameClient/ShellEscape.h.
// Standalone (no engine types): Tests/Catch2/escape_routing_tests.cpp.

#pragma once

#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

#include "GameClient/EscapeTarget.h"
#include "GameClient/InGameOverlay.h"
#include "GameClient/ShellButton.h"

class EscapeRouting
{
public:
	// pauseMenuVisible: the pause menu is open. inGameOverlays: the windows Esc closes first, topmost first.
	EscapeTarget route(bool pauseMenuVisible, const std::vector<InGameOverlay> &inGameOverlays) const;

	// The index of the button Esc presses on a shell screen, none when no Back or Cancel button is shown and enabled.
	// A Back or Cancel button of a panel over the screen (ButtonMultiBack, ButtonLoadCancel, ...) wins over the
	// screen's own ButtonBack or ButtonCancel; otherwise the first one in the list.
	std::optional<std::size_t> shellBackButton(const std::vector<ShellButton> &shellButtons) const;

	// "Screen.wnd:ButtonBack", "Screen.wnd:ButtonMultiBack", "Screen.wnd:ButtonCancel", "Screen.wnd:ButtonLoadCancel".
	bool isBackButtonName(std::string_view windowName) const;

private:
	// The name after the .wnd file: "ButtonBack" for "Screen.wnd:ButtonBack".
	std::string_view buttonName(std::string_view windowName) const;
};
