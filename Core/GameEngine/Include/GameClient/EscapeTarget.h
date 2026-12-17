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

// GeneralsX @feature fnc12 08/12/2026 What Esc acts on in a game (GameClient/EscapeRouting.h).

#pragma once

enum class EscapeTarget {
    PauseMenu,  // the pause (quit) menu: Esc opens it, or closes it when it is open
    Diplomacy,  // the player list Tab opens (Diplomacy.wnd): Esc closes it
    GeneralsPowers,  // the General's Powers window (ControlBar's purchase science): Esc closes it
    // GeneralsX @feature fnc12 09/12/2026 The online sign-in's windows over the main menu (GameClient/OnlineSignInWindows.h):
    // Esc presses their Cancel, which ends the sign-in.
    OnlineSignInProgress,  // "Signing in...", "Connecting..."
    OnlineSignInProviders,  // how to sign in (Telegram, Apple, Google)
    OnlineTelegramWays,  // Open Telegram or copy the browser link
    OnlineTelegramWaiting,  // waiting for the confirmation in Telegram
    OnlineBrowserWays,  // GeneralsX @feature fnc12 12/12/2026 Apple, Google: open the browser or copy the link
    OnlineBrowserWaiting,  // GeneralsX @feature fnc12 12/12/2026 waiting for the sign-in in the browser
};
