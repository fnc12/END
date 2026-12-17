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

// GeneralsX @bugfix fnc12 09/12/2026 -headless -lanNamesCheck: a LAN game of 8 humans with names of
// g_lanPlayerNameLength (20) Cyrillic letters goes through the game options string (what the host sends in the lobby
// and the replay header keeps) and back. The owner's Telegram name was cut at 12 letters in the online lobby.
// Checks: the options fit the lobby's message (m_lanMaxOptionsLength) uncut, every name comes back whole, and the
// names fit the lobby's messages (LANMessage::name). Output: "LAN_NAMES_CHECK ..." lines on stderr, the last one
// "LAN_NAMES_CHECK ok|error ..."; exit code 0 only when all hold.

#pragma once

#include "Lib/BaseType.h"

class LanNamesCheck {
  public:
    Bool requested = FALSE;

    Int run() const;
};

extern LanNamesCheck TheLanNamesCheck;
