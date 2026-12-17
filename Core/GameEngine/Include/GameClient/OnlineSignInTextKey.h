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

// GeneralsX @feature fnc12 09/12/2026 END online: the sign-in windows' words (GameClient/OnlineSignInTexts.h).

#pragma once

enum class OnlineSignInTextKey {
    SignInTitle,
    ProvidersBody,
    SignInWithTelegramButton,
    CancelButton,
    TelegramTitle,
    TelegramWaysBody,
    LinkCopiedNote,
    CopyFailedNote,
    TelegramNotOpenedNote,
    NoBrowserLinkNote,
    OpenTelegramButton,
    CopyLinkButton,
    // GeneralsX @feature fnc12 12/12/2026 Apple and Google.
    SignInWithAppleButton,
    SignInWithGoogleButton,
    AppleTitle,
    GoogleTitle,
    BrowserWaysBody,
    BrowserNotOpenedNote,
    BrowserWaitingBody,
    OpenBrowserButton,
    WaitingBody,
    SigningInBody,
    SignedInAs,
    ConnectingTo,
    CouldNotSignIn,
    CouldNotJoin,
    NotAvailable,
    SignOutButton,
    SignOutTooltip,
};
