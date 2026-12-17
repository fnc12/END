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

// GeneralsX @feature fnc12 09/12/2026 END online: the sign-in's windows (GameClient/OnlineSignInWindows.h).

#include "GameClient/OnlineSignInWindows.h"

#include "GameClient/EscapeRouting.h"

#include <utility>

void OnlineSignInWindows::showProgress() {
    this->wasCancelled = false;
    this->show(OnlineSignInWindow::Progress);
}

void OnlineSignInWindows::showProviders(std::vector<OnlineSignInProvider> providers) {
    this->providerList = std::move(providers);
    this->wasCancelled = false;
    this->show(OnlineSignInWindow::Providers);
}

void OnlineSignInWindows::chooseProvider(OnlineSignInProvider provider) {
    if (this->currentWindow != OnlineSignInWindow::Providers) {
        return;
    }
    this->chosen = provider;
    this->show(OnlineSignInWindow::Progress);
}

void OnlineSignInWindows::showTelegramWays() {
    this->copied = false;
    this->copyFailure = false;
    this->notOpened = false;
    this->show(OnlineSignInWindow::TelegramWays);
}

void OnlineSignInWindows::openTelegram(bool opened) {
    if (this->currentWindow != OnlineSignInWindow::TelegramWays) {
        return;
    }
    this->copied = false;
    this->copyFailure = false;
    this->notOpened = !opened;
    this->show(opened ? OnlineSignInWindow::TelegramWaiting : OnlineSignInWindow::TelegramWays);
}

void OnlineSignInWindows::copyLink(bool copiedToClipboard) {
    // GeneralsX @feature fnc12 12/12/2026 The browser's windows have COPY LINK too (the waiting one keeps it).
    if (this->currentWindow != OnlineSignInWindow::TelegramWays &&
        this->currentWindow != OnlineSignInWindow::BrowserWays &&
        this->currentWindow != OnlineSignInWindow::BrowserWaiting) {
        return;
    }
    this->copied = copiedToClipboard;
    this->copyFailure = !copiedToClipboard;
    this->notOpened = false;
    this->show(this->currentWindow);
}

void OnlineSignInWindows::showBrowserWays() {
    this->copied = false;
    this->copyFailure = false;
    this->notOpened = false;
    this->show(OnlineSignInWindow::BrowserWays);
}

void OnlineSignInWindows::openBrowser(bool opened) {
    if (this->currentWindow != OnlineSignInWindow::BrowserWays) {
        return;
    }
    this->copied = false;
    this->copyFailure = false;
    this->notOpened = !opened;
    this->show(opened ? OnlineSignInWindow::BrowserWaiting : OnlineSignInWindow::BrowserWays);
}

void OnlineSignInWindows::cancel() {
    if (this->currentWindow == OnlineSignInWindow::None) {
        return;
    }
    this->wasCancelled = true;
    this->show(OnlineSignInWindow::None);
}

void OnlineSignInWindows::close() {
    this->show(OnlineSignInWindow::None);
}

OnlineSignInWindow OnlineSignInWindows::window() const {
    return this->currentWindow;
}

const std::vector<OnlineSignInProvider>& OnlineSignInWindows::providers() const {
    return this->providerList;
}

OnlineSignInProvider OnlineSignInWindows::chosenProvider() const {
    return this->chosen;
}

bool OnlineSignInWindows::linkCopied() const {
    return this->copied;
}

bool OnlineSignInWindows::copyFailed() const {
    return this->copyFailure;
}

bool OnlineSignInWindows::telegramNotOpened() const {
    return this->notOpened && this->currentWindow == OnlineSignInWindow::TelegramWays;
}

bool OnlineSignInWindows::browserNotOpened() const {
    return this->notOpened && this->currentWindow == OnlineSignInWindow::BrowserWays;
}

bool OnlineSignInWindows::cancelled() const {
    return this->wasCancelled;
}

int OnlineSignInWindows::revision() const {
    return this->changes;
}

EscapeTarget OnlineSignInWindows::escapeTarget() const {
    // One sign-in window is open at a time; topmost first all the same, as EscapeRouting expects.
    const std::vector<InGameOverlay> signInWindows = {
        {EscapeTarget::OnlineBrowserWaiting, this->currentWindow == OnlineSignInWindow::BrowserWaiting},
        {EscapeTarget::OnlineBrowserWays, this->currentWindow == OnlineSignInWindow::BrowserWays},
        {EscapeTarget::OnlineTelegramWaiting, this->currentWindow == OnlineSignInWindow::TelegramWaiting},
        {EscapeTarget::OnlineTelegramWays, this->currentWindow == OnlineSignInWindow::TelegramWays},
        {EscapeTarget::OnlineSignInProviders, this->currentWindow == OnlineSignInWindow::Providers},
        {EscapeTarget::OnlineSignInProgress, this->currentWindow == OnlineSignInWindow::Progress},
    };
    return EscapeRouting().route(false, signInWindows);
}

void OnlineSignInWindows::show(OnlineSignInWindow nextWindow) {
    this->currentWindow = nextWindow;
    ++this->changes;
}
