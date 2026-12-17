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

// GeneralsX @bugfix fnc12 11/12/2026 The resolutions the Options menu offers (Common/DisplayModeFilter.h).

#include "Common/DisplayModeFilter.h"

#include <algorithm>

namespace {
    constexpr int smallestWidth = 800;

    constexpr int smallestBitDepth = 24;
}

std::vector<DisplayMode>
DisplayModeFilter::filter(const std::vector<DisplayMode>& deviceModes, int displayHeight, bool pillarboxed) const {
    std::vector<DisplayMode> displayModes;
    for (const DisplayMode& deviceMode: deviceModes) {
        const DisplayResolution& deviceResolution = deviceMode.displayResolution;
        if (deviceResolution.width < smallestWidth || deviceMode.bitDepth < smallestBitDepth) {
            continue;
        }
        if (displayHeight > 0 && deviceResolution.height > displayHeight) {
            continue;
        }
        const int narrowestWidth = this->narrowestWidth(deviceResolution.height);
        const int widestWidth = this->widestWidth(deviceResolution.height);
        DisplayMode displayMode = deviceMode;
        if (pillarboxed) {
            displayMode.displayResolution.width = std::clamp(deviceResolution.width, narrowestWidth, widestWidth);
        } else if (deviceResolution.width < narrowestWidth || deviceResolution.width > widestWidth) {
            continue;
        }
        if (std::find(displayModes.begin(), displayModes.end(), displayMode) == displayModes.end()) {
            displayModes.push_back(displayMode);
        }
    }
    return displayModes;
}

int DisplayModeFilter::narrowestWidth(int height) const {
    return height * 4 / 3;
}

// Rounded up: 1366x768 is the 16:9 of laptops, though 768 * 16 / 9 is 1365.3.
int DisplayModeFilter::widestWidth(int height) const {
    return (height * 16 + 8) / 9;
}
