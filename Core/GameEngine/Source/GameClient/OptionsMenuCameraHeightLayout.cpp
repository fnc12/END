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

#include "GameClient/OptionsMenuCameraHeightLayout.h"

namespace {
    // The gap is a twentieth of the row: 22 of EA's 800x600 units in the scroll speed row (444 wide).
    int gapWidth(const WindowRectangle& row) {
        return row.width / 20;
    }

    int partWidth(const WindowRectangle& row) {
        return (row.width - gapWidth(row)) / 2;
    }
}

std::string_view OptionsMenuCameraHeightLayout::scrollSpeedLabelName() const {
    return "OptionsMenu.wnd:ScrollSpeedLabel";
}

std::string_view OptionsMenuCameraHeightLayout::scrollSpeedSliderName() const {
    return "OptionsMenu.wnd:SliderScrollSpeed";
}

std::string_view OptionsMenuCameraHeightLayout::cameraHeightLabelName() const {
    return "OptionsMenu.wnd:CameraHeightLabel";
}

std::string_view OptionsMenuCameraHeightLayout::cameraHeightSliderName() const {
    return "OptionsMenu.wnd:SliderCameraHeight";
}

WindowRectangle OptionsMenuCameraHeightLayout::leftPart(const WindowRectangle& row) const {
    WindowRectangle part = row;
    part.width = partWidth(row);
    return part;
}

WindowRectangle OptionsMenuCameraHeightLayout::rightPart(const WindowRectangle& row) const {
    WindowRectangle part = row;
    part.width = partWidth(row);
    part.x = row.x + row.width - part.width;
    return part;
}
