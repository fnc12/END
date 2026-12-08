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
// Standalone (no engine types): Tests/Catch2/escape_routing_tests.cpp.

#pragma once

#include <vector>

#include "GameClient/EscapeTarget.h"
#include "GameClient/InGameOverlay.h"

class EscapeRouting
{
public:
	// pauseMenuVisible: the pause menu is open. inGameOverlays: the windows Esc closes first, topmost first.
	EscapeTarget route(bool pauseMenuVisible, const std::vector<InGameOverlay> &inGameOverlays) const;
};
