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

// GeneralsX @feature fnc12 14/12/2026 The map dialog's places (GameClient/MapSelectDialogLayout.h).

#include "GameClient/MapSelectDialogLayout.h"

#include <algorithm>
#include <cmath>

int MapSelectDialogLayout::scaled(int length, int screenHeight) const {
    return static_cast<int>(std::lround(length * static_cast<double>(screenHeight) / 600.0));
}

MapSelectDialogPlaces MapSelectDialogLayout::placesFor(int screenWidth, int screenHeight) const {
    MapSelectDialogPlaces places;
    const int marginX = static_cast<int>(std::lround(screenWidth * 0.05));
    const int marginY = static_cast<int>(std::lround(screenHeight * 0.06));
    places.panel = {marginX, marginY, screenWidth - 2 * marginX, screenHeight - 2 * marginY};
    const WindowRectangle& panel = places.panel;
    const int padding = this->scaled(14, screenHeight);
    const int rowHeight = this->scaled(24, screenHeight);
    const int gap = this->scaled(8, screenHeight);

    places.title = {panel.x + padding, panel.y + padding, panel.width - 2 * padding, rowHeight};

    const int tabsY = places.title.y + places.title.height + this->scaled(6, screenHeight);
    const int tabGap = this->scaled(6, screenHeight);
    const int innerWidth = panel.width - 2 * padding;
    const int tabCount = static_cast<int>(places.tabs.size());
    const int tabWidth = std::min(this->scaled(150, screenHeight), (innerWidth - (tabCount - 1) * tabGap) / tabCount);
    for (int index = 0; index < tabCount; ++index) {
        places.tabs.at(index) = {panel.x + padding + index * (tabWidth + tabGap), tabsY, tabWidth, rowHeight};
    }

    const int contentTop = tabsY + rowHeight + gap;
    const int contentBottom = panel.y + panel.height - padding;
    const int contentHeight = contentBottom - contentTop;
    // GeneralsX @feature fnc12 16/12/2026 A wider column (0.32 before): the preview and the map's text under it.
    const int columnWidth = static_cast<int>(std::lround((panel.width - 3 * padding) * 0.38));
    const int columnX = panel.x + panel.width - padding - columnWidth;
    const int buttonHeight = this->scaled(30, screenHeight);
    const int buttonWidth = std::min(columnWidth, this->scaled(200, screenHeight));
    const int buttonX = columnX + columnWidth - buttonWidth;

    places.cancelButton = {buttonX, contentBottom - buttonHeight, buttonWidth, buttonHeight};
    places.acceptButton = {buttonX, places.cancelButton.y - gap - buttonHeight, buttonWidth, buttonHeight};

    // The preview as big as the column allows with at least EA's 110 pixels (of 600) left for the map's text under it.
    const int columnTop = contentTop;
    const int columnBottom = places.acceptButton.y - gap;
    const int mapInfoMinimumHeight = this->scaled(110, screenHeight);
    const int previewSide = std::max(0, std::min(columnWidth, columnBottom - columnTop - gap - mapInfoMinimumHeight));
    places.preview = {columnX + (columnWidth - previewSide) / 2, columnTop, previewSide, previewSide};
    const int mapInfoTop = places.preview.y + places.preview.height + gap;
    places.mapInfo = {columnX, mapInfoTop, columnWidth, std::max(0, columnBottom - mapInfoTop)};

    places.mapList = {panel.x + padding, contentTop, columnX - padding - (panel.x + padding), contentHeight};
    return places;
}
