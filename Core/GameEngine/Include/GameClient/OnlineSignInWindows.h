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

// GeneralsX @feature fnc12 09/12/2026 END online: the sign-in's windows over the main menu, as the owner asked
// (09/12/2026): signing in is the player's own choice, never hidden behind the Online Lobby button.
//   - No stored sign-in: Providers, a window of its own with one button per provider the server has (SIGN IN WITH
//     TELEGRAM, APPLE, GOOGLE) and CANCEL.
//   - SIGN IN WITH TELEGRAM: Progress while the server opens the login, then TelegramWays: OPEN TELEGRAM (the native
//     app, the bot's chat) or COPY LINK (the browser link, shown in the window, onto the clipboard).
//   - OPEN TELEGRAM: TelegramWaiting until the confirmation comes; Telegram that did not open goes back to
//     TelegramWays with a note. COPY LINK stays in TelegramWays (the note says it is copied).
//   - GeneralsX @feature fnc12 12/12/2026 SIGN IN WITH APPLE or GOOGLE (shown when the server has them): Progress while
//     the server opens the login, then BrowserWays: OPEN BROWSER (the link in the system browser) or COPY LINK (the
//     link, shown in the window, onto the clipboard: another browser or a phone). OPEN BROWSER: BrowserWaiting, which
//     keeps COPY LINK; a browser that did not open goes back to BrowserWays with a note.
//   - Signed in: the window closes and the lobby opens. CANCEL, or Esc, ends it from any window.
// Esc goes through EscapeRouting (the topmost window, GameClient/EscapeRouting.h) like the windows over a game.
// Standalone (no engine types): Tests/Catch2/online_sign_in_windows_tests.cpp. OnlineConnectDialog draws the windows.

#pragma once

#include <vector>

#include "GameClient/EscapeTarget.h"
#include "GameClient/OnlineSignInProvider.h"
#include "GameClient/OnlineSignInWindow.h"

class OnlineSignInWindows {
  public:
    // The sign-in started (a stored one is being tried, or a request is on its way).
    void showProgress();

    // No stored sign-in: the player chooses among `providers` (the server's; in this order, one button each).
    void showProviders(std::vector<OnlineSignInProvider> providers);

    // The player chose a provider (the server is asked next).
    void chooseProvider(OnlineSignInProvider provider);

    // The Telegram login is open on the server: OPEN TELEGRAM or COPY LINK.
    void showTelegramWays();

    // OPEN TELEGRAM was pressed; `opened`: the app or the t.me page opened.
    void openTelegram(bool opened);

    // COPY LINK was pressed; `copied`: the link is on the clipboard.
    void copyLink(bool copiedToClipboard);

    // GeneralsX @feature fnc12 12/12/2026 The Apple or Google login is open on the server: OPEN BROWSER or COPY LINK.
    void showBrowserWays();

    // OPEN BROWSER was pressed; `opened`: the system browser took the link.
    void openBrowser(bool opened);

    // Cancel (a button or Esc): no window.
    void cancel();

    // Signed in, or failed (the dialog shows its own message): no window.
    void close();

    OnlineSignInWindow window() const;

    const std::vector<OnlineSignInProvider>& providers() const;

    // The provider chosen last.
    OnlineSignInProvider chosenProvider() const;

    // Notes in TelegramWays.
    bool linkCopied() const;
    bool copyFailed() const;
    bool telegramNotOpened() const;
    bool browserNotOpened() const;

    bool cancelled() const;

    // Grows with every change of what the window shows (the dialog redraws when it changes).
    int revision() const;

    // What Esc acts on now: the open sign-in window, PauseMenu when none is open (in the shell: nothing).
    EscapeTarget escapeTarget() const;

  private:
    void show(OnlineSignInWindow nextWindow);

    OnlineSignInWindow currentWindow = OnlineSignInWindow::None;
    std::vector<OnlineSignInProvider> providerList;
    OnlineSignInProvider chosen = OnlineSignInProvider::Telegram;
    bool copied = false;
    bool copyFailure = false;
    bool notOpened = false;
    bool wasCancelled = false;
    int changes = 0;
};
