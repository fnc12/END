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

// GeneralsX @feature fnc12 08/12/2026 One step of -shellClicks (GameClient/ShellClicks.h) and how long after the step
// before it (or the shell's start) it comes.

#pragma once

#include <variant>

#include "GameClient/ShellButtonPress.h"
#include "GameClient/ShellComboBoxSelection.h"
#include "GameClient/ShellDisplayReport.h"
#include "GameClient/ShellGameReport.h"
#include "GameClient/ShellKeyPress.h"
#include "GameClient/ShellMouseClick.h"
#include "GameClient/ShellMouseHover.h"
#include "GameClient/ShellMouseSideButtonPress.h"
#include "GameClient/ShellQuit.h"
#include "GameClient/ShellScreenshot.h"
#include "GameClient/ShellWindowReport.h"

struct ShellClick {
    std::variant<ShellButtonPress,
                 ShellComboBoxSelection,
                 ShellScreenshot,
                 ShellDisplayReport,
                 ShellQuit,
                 ShellMouseClick,
                 ShellKeyPress,
                 ShellWindowReport,
                 ShellGameReport,
                 ShellMouseSideButtonPress,
                 ShellMouseHover>
        action;

    double seconds = 0.0;
};
