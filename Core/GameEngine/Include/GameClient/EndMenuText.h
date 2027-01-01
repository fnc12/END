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

// The text of END's own main menu buttons. They stand next to EA's buttons, whose
// labels are all capitals (NETWORK, BACK), so they are in capitals too: the owner's playtest of 09/12/2026 found
// "Online Lobby" next to NETWORK. GameTextManager::fetch returns these for their labels (GUI:EndOnlineLobby).
// Standalone (no engine types): Tests/Catch2/end_menu_text_tests.cpp.

#pragma once

#include <string>
#include <string_view>

class EndMenuText {
  public:
    // GUI:EndOnlineLobby, the main menu's button to END online (and the title of its dialogs).
    std::wstring_view onlineLobby(bool russian) const;

    // No lower case letter, Latin or Cyrillic: how EA writes its menu buttons.
    bool isMenuCase(std::wstring_view text) const;

    // The title of the lobby, EA's LAN lobby in both modes, in the language of EA's own
    // title (GUI:LANLobby): online the main menu's button (ONLINE LOBBY); on the LAN EA's title, but in Russian
    // "LOBBY OF THE LOCAL NETWORK" instead of EA's "ENTRANCE HALL OF THE LOCAL NETWORK", which the owner found absurd (09/12/2026).
    std::wstring_view lobbyTitle(bool online, std::wstring_view eaTitle) const;

    // GUI:GeneralsXTitle, the Options menu's button to GeneralsX's own settings and
    // the title of their window (the owner's decision of 10/12/2026: from Options, not from the main menu).
    std::wstring_view generalsXOptions(bool russian) const;

    // GUI:GeneralsXCredit, the small line at the bottom of that window: who made it.
    std::wstring_view generalsXCredit(bool russian) const;

    // GUI:EndMaps, the map dialog's tab of END's own maps (GameClient/MapListTabs.h),
    // next to EA's "Official Maps" and "Unofficial Maps" tabs and written like them (the owner's wording "END Maps").
    std::wstring_view endMaps(bool russian) const;

    // GUI:EndMapAuthor, before the author's name under the map dialog's preview
    // (GameClient/MapInfoText.h), written like EA's "Players:" (GUI:NumPlayers) above it.
    std::wstring_view mapAuthor(bool russian) const;
    // GUI:EndMapNeedsNewerEnd, after the name of a map of a newer END in the map lists (its
    // format version is newer than this build reads, end_map::FormatVersionRule): listed, not playable.
    std::wstring_view mapNeedsNewerEnd(bool russian) const;
    // Instead of it when the map's file says which END it needs
    // (end_map::FormatVersionProbe::minimumEndVersion, "0.1.6"): "needs END 0.1.6 or newer".
    std::wstring mapNeedsEnd(std::wstring_view version, bool russian) const;

    // The main menu's line about a newer END (GameClient/UpdateNoticeLine.h), the owner's
    // wording: "END 0.1.5 is available - download". Not in capitals: it is a link under the version, not a menu button.
    std::wstring updateAvailable(std::wstring_view version, bool russian) const;

    // The Options menu's label over the camera height slider (GameClient/CameraHeightPercent.h), written like EA's
    // "Scroll Speed" next to it, with the setting: "Camera Height: 250%".
    std::wstring cameraHeight(int percent, bool russian) const;

    // The text has Cyrillic letters. EA's own text in Russian (a Russian CSF such as 00RussianZH.big over an English
    // install, whose registry language stays "english") tells END's buttons to be in Russian too.
    bool isRussianText(std::wstring_view text) const;
};
