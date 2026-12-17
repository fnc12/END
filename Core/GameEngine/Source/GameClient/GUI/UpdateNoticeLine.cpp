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

// GeneralsX @feature fnc12 15/12/2026 The main menu's line about a newer END (GameClient/UpdateNoticeLine.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameClient/UpdateNoticeLine.h"

#include "Common/NameKeyGenerator.h"
#include "Common/UpdateCheck.h"
#include "GameClient/DisplayString.h"
#include "GameClient/EndMenuText.h"
#include "GameClient/GadgetPushButton.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/OnlineConnectDialog.h"

#include "PlatformBrowser.h"

#include <cstdio>
#include <string>

namespace {
    constexpr const char* lineName = "MainMenu.wnd:EndUpdateNotice";

    constexpr Int padding = 4;
}

void UpdateNoticeLine::keyName() const {
    TheNameKeyGenerator->nameToKey(lineName);
}

void UpdateNoticeLine::update(GameWindow& parent, GameWindow& versionLabel) {
    if (line != nullptr || !TheUpdateCheck.hasNewerRelease() || TheWindowManager == nullptr) {
        return;
    }
    ICoord2D labelPosition;
    ICoord2D labelSize;
    versionLabel.winGetPosition(&labelPosition.x, &labelPosition.y);
    versionLabel.winGetSize(&labelSize.x, &labelSize.y);
    GameFont* font = versionLabel.winGetFont();

    WinInstanceData instanceData;
    instanceData.init();
    BitSet(instanceData.m_style, GWS_PUSH_BUTTON | GWS_MOUSE_TRACK);
    instanceData.m_id = TheNameKeyGenerator->nameToKey(lineName);
    instanceData.m_decoratedNameString = lineName;
    line = TheWindowManager->gogoGadgetPushButton(&parent,
                                                  WIN_STATUS_ENABLED,
                                                  labelPosition.x,
                                                  labelPosition.y - labelSize.y,
                                                  labelSize.x,
                                                  labelSize.y,
                                                  &instanceData,
                                                  nullptr,
                                                  FALSE);
    if (line == nullptr) {
        return;
    }
    if (font != nullptr) {
        line->winSetFont(font);
    }
    const std::wstring version(TheUpdateCheck.newerVersion().begin(), TheUpdateCheck.newerVersion().end());
    const std::wstring text = EndMenuText().updateAvailable(version, OnlineConnectDialog::russianTexts());
    GadgetButtonSetText(line, UnicodeString(text.c_str()));
    // No frame and no fill in any state: only the text, like a link.
    for (Int index = 0; index < MAX_DRAW_DATA; ++index) {
        line->winSetEnabledColor(index, WIN_COLOR_UNDEFINED);
        line->winSetEnabledBorderColor(index, WIN_COLOR_UNDEFINED);
        line->winSetDisabledColor(index, WIN_COLOR_UNDEFINED);
        line->winSetDisabledBorderColor(index, WIN_COLOR_UNDEFINED);
        line->winSetHiliteColor(index, WIN_COLOR_UNDEFINED);
        line->winSetHiliteBorderColor(index, WIN_COLOR_UNDEFINED);
    }
    const Color shadow = GameMakeColor(0, 0, 0, 255);
    line->winSetEnabledTextColors(GameMakeColor(110, 200, 255, 255), shadow);
    line->winSetHiliteTextColors(GameMakeColor(255, 255, 255, 255), shadow);
    line->winSetDisabledTextColors(GameMakeColor(110, 200, 255, 255), shadow);
    // As wide as its text, so the click lands on the words, from the version's left edge.
    if (DisplayString* displayString = line->winGetInstanceData()->getTextDisplayString()) {
        if (font != nullptr) {
            displayString->setFont(font);
        }
        Int textWidth = 0;
        Int textHeight = 0;
        displayString->getSize(&textWidth, &textHeight);
        if (textWidth > 0) {
            line->winSetSize(textWidth + 2 * padding, labelSize.y);
        }
        line->winSetPosition(labelPosition.x - padding, labelPosition.y - labelSize.y);
    }
    std::fprintf(stderr,
                 "UPDATE_NOTICE shown version=%s url=%s\n",
                 TheUpdateCheck.newerVersion().c_str(),
                 TheUpdateCheck.downloadUrl().c_str());
}

Bool UpdateNoticeLine::owns(const GameWindow* control) const {
    return line != nullptr && control == line;
}

void UpdateNoticeLine::openDownloadPage() const {
    const std::string& url = TheUpdateCheck.downloadUrl();
    std::fprintf(stderr, "UPDATE_NOTICE open url=%s\n", url.c_str());
    Platform::OpenBrowserURL(url.c_str());
}

void UpdateNoticeLine::destroy() {
    if (line != nullptr && TheWindowManager != nullptr) {
        TheWindowManager->winDestroy(line);
    }
    line = nullptr;
}
