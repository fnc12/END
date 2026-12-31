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

// What Esc (MSG_META_OPTIONS) acts on in a game: the topmost thing first. An open
// pause menu is closed; otherwise the first open window over the game (the player list Tab opens, the General's Powers
// window, ...) is closed; only with none of them open does Esc open the pause menu. These windows do not take the
// keyboard focus, so their own Esc handlers never see the key: Esc reaches CommandTranslator as MSG_META_OPTIONS.
// The owner's playtest of 08/12/2026: Esc on the Tab player list opened the pause menu over it.
// In the shell, Esc presses the Back (or Cancel) button of the screen on top
// (shellBackButton). EA wrote an Esc handler for each shell screen by hand and the main menu has none, so Esc did
// nothing on its submenus (the owner's playtest of 09/12/2026: Esc on MULTIPLAYER). The engine side, which finds
// the buttons and presses the chosen one: GameClient/ShellEscape.h.
// A message box (EA's MessageBox.wnd, QuitMessageBox.wnd, ExtendedMessageBox.wnd)
// answers Esc and Enter (messageBoxButton): the box takes the keyboard focus but EA never handled a key on it, so the
// MAP LINK box's single OK button (and every other OK-only box) could only be clicked. The engine side, which finds
// the buttons of the modal box on top and presses the chosen one: GameClient/MessageBoxKeys.h.
// A close button counts as a Back button: the GeneralsX settings window, opened
// over the Options menu, cancels with its ButtonClose (the window file is shared with the base game, so the name stays).
// The Back side button of the mouse in a match (routeBack) closes the same window over the game as Esc, but never opens
// or closes the pause menu; the engine side: GameClient/MouseSideButtons.h.
// Standalone (no engine types): Tests/Catch2/escape_routing_tests.cpp.

#pragma once

#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

#include "GameClient/EscapeTarget.h"
#include "GameClient/InGameOverlay.h"
#include "GameClient/MessageBoxKey.h"
#include "GameClient/ShellButton.h"

class EscapeRouting {
  public:
    // pauseMenuVisible: the pause menu is open. inGameOverlays: the windows Esc closes first, topmost first.
    EscapeTarget route(bool pauseMenuVisible, const std::vector<InGameOverlay>& inGameOverlays) const;

    // The window the Back side button closes in a match: the one Esc closes first. None with the pause menu open or
    // with no window open over the game: Back leaves the pause menu alone.
    std::optional<EscapeTarget> routeBack(bool pauseMenuVisible,
                                          const std::vector<InGameOverlay>& inGameOverlays) const;

    // The index of the button Esc presses on a shell screen, none when no Back or Cancel button is shown and enabled.
    // A Back or Cancel button of a panel over the screen (ButtonMultiBack, ButtonLoadCancel, ...) wins over the
    // screen's own ButtonBack or ButtonCancel; otherwise the first one in the list.
    std::optional<std::size_t> shellBackButton(const std::vector<ShellButton>& shellButtons) const;

    // "Screen.wnd:ButtonBack", "Screen.wnd:ButtonMultiBack", "Screen.wnd:ButtonCancel", "Screen.wnd:ButtonLoadCancel",
    // and a window's close button, "Window.wnd:ButtonClose" (GeneralsXMenu.wnd's CANCEL, PopupPlayerInfo.wnd's CLOSE).
    bool isBackButtonName(std::string_view windowName) const;

    // The index of the button `key` presses on a message box, none when the key leaves the box alone. Only the shown
    // and enabled buttons of a message box count (isMessageBoxButtonName). With one button (OK, or only CANCEL) Esc
    // presses it and Enter presses it when it is OK; with several, Esc presses CANCEL, or NO when there is no CANCEL,
    // and Enter presses nothing (the player chooses with the mouse which of them goes ahead).
    std::optional<std::size_t> messageBoxButton(MessageBoxKey key, const std::vector<ShellButton>& buttons) const;

    // "MessageBox.wnd:ButtonOk", "QuitMessageBox.wnd:ButtonNo", "ExtendedMessageBox.wnd:ButtonCancel", ...: the OK,
    // YES, NO and CANCEL buttons of a layout whose file name ends with MessageBox.wnd.
    bool isMessageBoxButtonName(std::string_view windowName) const;

  private:
    // The name after the .wnd file: "ButtonBack" for "Screen.wnd:ButtonBack".
    std::string_view buttonName(std::string_view windowName) const;

    // The .wnd file before the name: "MessageBox.wnd" for "MessageBox.wnd:ButtonOk", empty without one.
    std::string_view layoutName(std::string_view windowName) const;
};
