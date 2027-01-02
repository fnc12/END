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

// "@game" in -shellClicks (GameClient/ShellClicks.h): one line "SHELL_GAME inGame=0|1 map='<the map's path>'
// inputEnabled=0|1 frame=<logic frame>", for a check that a menu started the game on the map it chose, and that a
// campaign cinematic (the player's input off) ends when Esc skips it (GameClient/CinematicSkip.h).

#pragma once

struct ShellGameReport {};
