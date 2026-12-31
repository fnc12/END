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

// -shellClicks "<window>,<seconds>;<window>,<seconds>;...": once the shell runs,
// presses those menu buttons one after another, each <seconds> after the one before, the way a click does (the
// button's owner gets GBM_SELECTED with the button). For screenshots and checks of the menus on a machine nobody
// uses, without moving its mouse: the player release's check of the skirmish map list
// (docs/HOWTO/END-RELEASE.md). Each press prints "SHELL_CLICK window=<name> found=yes|no". Only buttons that exist
// and are shown are pressed; a missing one is skipped. Called from Shell::update; it never touches the game logic.
//
// More steps, for the check of a resolution change through OPTIONS
// (scripts/qa/display/): "<window>=<entry text>,<seconds>" selects a combo box's entry by its text
// ("SHELL_CLICK window=<name> entry='<text>' found=yes|no"), "@screenshot", "@display" (the display's mode and the
// frames it presented: GameClient/ShellDisplayReport.h) and "@quit".
//
// Steps that go through the input as a player's do, for the checks of the skirmish
// map dialog (scripts/qa/menus/): "@click:<window>" (GameClient/ShellMouseClick.h), "@key:escape", "@key:enter"
// and "@key:<a-z>" (GameClient/ShellKeyPress.h); and reports: "@state:<window>" (GameClient/ShellWindowReport.h), "@game"
// (GameClient/ShellGameReport.h). "<list box>=<entry text>" selects a list box's entry.
//
// "@mouse:back" and "@mouse:forward": a side mouse button through the mouse device
// (GameClient/ShellMouseSideButtonPress.h), for the check of the side buttons in the menus (scripts/qa/menus/).

//
// "@hover:<window>": the mouse rests on a window, so its tooltip shows
// (GameClient/ShellMouseHover.h), for the check of the build buttons' "Requires:" line (scripts/qa/menus/).

#pragma once

#include <chrono>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "GameClient/ShellClick.h"
#include "Lib/ICoord2D.h"

// The shell's own (made from CommandLineData::shellClicks with the Shell, Shell::update updates it).
class ShellClicks {
  public:
    // Parses the -shellClicks argument, once: Shell::init runs again on every resolution change
    // (recreateWindowLayouts), which can be a step of these very clicks. A malformed one prints "SHELL_CLICK error".
    explicit ShellClicks(const std::string& clicks);

    // Once per shell update: presses the next button when its time has come.
    void update();

  private:
    // The -shellClicks argument; FALSE when it is malformed.
    bool parse(std::string_view clicks);

    void perform(const ShellButtonPress& shellButtonPress);

    void perform(const ShellComboBoxSelection& shellComboBoxSelection);

    void perform(const ShellScreenshot& shellScreenshot);

    void perform(const ShellDisplayReport& shellDisplayReport);

    void perform(const ShellQuit& shellQuit);

    void perform(const ShellMouseClick& shellMouseClick);

    void perform(const ShellKeyPress& shellKeyPress);

    void perform(const ShellWindowReport& shellWindowReport);

    void perform(const ShellGameReport& shellGameReport);

    void perform(const ShellMouseSideButtonPress& shellMouseSideButtonPress);

    void perform(const ShellMouseHover& shellMouseHover);

    // The middle of that window on the screen; none when it does not exist, is hidden or there is no message stream.
    std::optional<ICoord2D> windowCenter(const std::string& windowName) const;

    // The side button of "back" or "forward"; None for any other name.
    MouseSideButton mouseSideButton(std::string_view buttonName) const;

    // The key code of "escape" or "enter"; 0 for any other name.
    unsigned char keyCode(std::string_view keyName) const;

    std::vector<ShellClick> clicks;
    size_t next = 0;
    bool started = false;
    std::chrono::steady_clock::time_point lastTime;
    unsigned int reportedPresentedFrames = 0;
    unsigned int reportedFailedPresents = 0;
};
