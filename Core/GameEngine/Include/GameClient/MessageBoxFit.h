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

// GeneralsX @bugfix fnc12 09/12/2026 EA's message box (MessageBox.wnd, the one of "Please select a file") sized to its
// words: the END sign-in windows use it. The owner's review of 09/12/2026 found them big black rectangles with little
// text in them: the box had been stretched to 70% of the screen. Now it is EA's box as wide as EA made it, wider only
// for a word that does not fit (the browser link), a longer title or longer buttons, and as tall as its words.
// Standalone (no engine types): Tests/Catch2/message_box_fit_tests.cpp.

#pragma once

#include "GameClient/MessageBoxFitInput.h"
#include "GameClient/MessageBoxLayout.h"

class MessageBoxFit {
  public:
    // EA's static text wraps its words this much narrower than the window (W3DStaticText.cpp).
    static constexpr int staticTextWrapInset = 10;

    int boxWidth(const MessageBoxFitInput& input) const;

    // The message's window: the box but for the margins. Its words wrap at this less staticTextWrapInset.
    int messageWidth(const MessageBoxFitInput& input) const;

    // messageTextHeight: the message's height wrapped at its width.
    MessageBoxLayout layout(const MessageBoxFitInput& input, int messageTextHeight) const;

  private:
    // A button wide enough for its label, never narrower than EA's.
    int buttonWidth(const MessageBoxFitInput& input, int textWidth) const;

    int buttonRowWidth(const MessageBoxFitInput& input) const;

    // GeneralsX @feature fnc12 12/12/2026 The width of stacked buttons: the widest one's.
    int stackedButtonWidth(const MessageBoxFitInput& input) const;
};
