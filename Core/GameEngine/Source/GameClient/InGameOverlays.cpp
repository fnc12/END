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

// The windows over a game that Esc and Back close first (GameClient/InGameOverlays.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameClient/InGameOverlays.h"

#include "GameClient/ControlBar.h"
#include "GameClient/GUICallbacks.h"

std::vector<InGameOverlay> InGameOverlays::list() const {
    return {
        {EscapeTarget::Diplomacy, IsDiplomacyVisible()},
        {EscapeTarget::GeneralsPowers, TheControlBar != nullptr && TheControlBar->isPurchaseScienceVisible()},
    };
}

void InGameOverlays::close(EscapeTarget escapeTarget) const {
    switch (escapeTarget) {
        case EscapeTarget::Diplomacy:
            HideDiplomacy(FALSE);
            break;
        case EscapeTarget::GeneralsPowers:
            if (TheControlBar != nullptr) {
                TheControlBar->hidePurchaseScience();
            }
            break;
        // The pause menu is not a window over the game; the online sign-in's windows are the shell's (their own Esc:
        // OnlineConnectDialog).
        case EscapeTarget::PauseMenu:
        case EscapeTarget::OnlineSignInProgress:
        case EscapeTarget::OnlineSignInProviders:
        case EscapeTarget::OnlineTelegramWays:
        case EscapeTarget::OnlineTelegramWaiting:
        case EscapeTarget::OnlineBrowserWays:
        case EscapeTarget::OnlineBrowserWaiting:
            break;
    }
}
