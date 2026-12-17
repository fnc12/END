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

// GeneralsX @bugfix fnc12 09/12/2026 EA's message box sized to its words (GameClient/MessageBoxFit.h).

#include "GameClient/MessageBoxFit.h"

#include <algorithm>

int MessageBoxFit::boxWidth(const MessageBoxFitInput& input) const {
    // A few pixels more than the measured line, so it does not wrap on rounding.
    constexpr int slack = 4;
    int width = input.boxWidth;
    width = std::max(width, input.messageTextWidth + staticTextWrapInset + slack + 2 * input.margin);
    width = std::max(width, input.titleTextWidth + 2 * input.titleLeft);
    width = std::max(width,
                     (input.stackButtons ? this->stackedButtonWidth(input) : this->buttonRowWidth(input)) +
                         2 * input.margin);
    return std::min(width, input.screenWidth * 9 / 10);
}

int MessageBoxFit::messageWidth(const MessageBoxFitInput& input) const {
    return this->boxWidth(input) - 2 * input.margin;
}

MessageBoxLayout MessageBoxFit::layout(const MessageBoxFitInput& input, int messageTextHeight) const {
    MessageBoxLayout layout;
    const int width = this->boxWidth(input);
    layout.titleWidth = width - 2 * input.titleLeft;
    layout.message.x = input.margin;
    layout.message.y = input.titleBarHeight + input.margin;
    layout.message.width = width - 2 * input.margin;
    layout.message.height = messageTextHeight;
    const int buttonsTop = layout.message.y + layout.message.height + input.margin;
    const int count = static_cast<int>(input.buttonTextWidths.size());
    // GeneralsX @feature fnc12 12/12/2026 Stacked buttons: a column in the middle, half a margin apart.
    const int stackGap = input.margin / 2;
    const int buttonsHeight =
        input.stackButtons && count > 0 ? count * input.buttonHeight + (count - 1) * stackGap : input.buttonHeight;
    layout.box.width = width;
    layout.box.height = buttonsTop + buttonsHeight + input.bottomMargin;
    layout.box.x = (input.screenWidth - layout.box.width) / 2;
    layout.box.y = std::max(0, (input.screenHeight - layout.box.height) / 2);
    if (input.stackButtons) {
        const int columnWidth = std::min(this->stackedButtonWidth(input), width - 2 * input.margin);
        int top = buttonsTop;
        for (int index = 0; index < count; ++index) {
            MessageBoxRectangle button;
            button.width = columnWidth;
            button.height = input.buttonHeight;
            button.x = (width - columnWidth) / 2;
            button.y = top;
            layout.buttons.push_back(button);
            top += input.buttonHeight + stackGap;
        }
        return layout;
    }
    // The row in the middle, as wide as its buttons; a row wider than the box shares the box.
    const int rowWidth = this->buttonRowWidth(input);
    const int roomForRow = width - 2 * input.margin;
    int left = rowWidth <= roomForRow ? (width - rowWidth) / 2 : input.margin;
    for (const int textWidth: input.buttonTextWidths) {
        MessageBoxRectangle button;
        button.width = rowWidth <= roomForRow ? this->buttonWidth(input, textWidth)
                                              : (roomForRow - input.margin * (count - 1)) / count;
        button.height = input.buttonHeight;
        button.x = left;
        button.y = buttonsTop;
        layout.buttons.push_back(button);
        left += button.width + input.margin;
    }
    return layout;
}

int MessageBoxFit::buttonWidth(const MessageBoxFitInput& input, int textWidth) const {
    // Half a button's height of room on each side of the label.
    return std::max(input.buttonWidth, textWidth + input.buttonHeight);
}

int MessageBoxFit::buttonRowWidth(const MessageBoxFitInput& input) const {
    int width = 0;
    for (const int textWidth: input.buttonTextWidths) {
        width += this->buttonWidth(input, textWidth);
    }
    const int count = static_cast<int>(input.buttonTextWidths.size());
    if (count > 1) {
        width += input.margin * (count - 1);
    }
    return width;
}

int MessageBoxFit::stackedButtonWidth(const MessageBoxFitInput& input) const {
    int width = 0;
    for (const int textWidth: input.buttonTextWidths) {
        width = std::max(width, this->buttonWidth(input, textWidth));
    }
    return width;
}
