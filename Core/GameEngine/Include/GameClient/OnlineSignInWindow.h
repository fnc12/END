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

// GeneralsX @feature fnc12 09/12/2026 END online: which sign-in window is over the main menu (GameClient/OnlineSignInWindows.h).

#pragma once

enum class OnlineSignInWindow
{
	None,
	Progress,          // "Signing in...", "Connecting..." with Cancel
	Providers,         // SIGN IN WITH TELEGRAM, SIGN IN WITH APPLE, SIGN IN WITH GOOGLE (the ones the server has), CANCEL
	TelegramWays,      // OPEN TELEGRAM, COPY LINK (the browser link shown), CANCEL
	TelegramWaiting,   // "Waiting for confirmation in Telegram..." with Cancel
	// GeneralsX @feature fnc12 12/12/2026 Apple and Google: the sign-in happens in the browser.
	BrowserWays,       // OPEN BROWSER, COPY LINK (the link shown), CANCEL
	BrowserWaiting,    // "Waiting for you to sign in in the browser..." with COPY LINK and CANCEL
};
