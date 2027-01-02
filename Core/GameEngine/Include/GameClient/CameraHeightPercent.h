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

// The player's camera height setting: the Options menu's "Camera Height" slider and Options.ini's CameraHeightPercent,
// in percent of EA's highest camera (100 = EA's, the default; up to 500 where the map allows, GameClient/CameraZoomOut.h).
// It replaces GeneralsX's MaxCameraHeight (an absolute height, from the GeneralsX settings window), which is read once
// into the percent. Standalone (no engine types): Tests/Catch2/camera_height_percent_tests.cpp.

#pragma once

#include <string_view>

class CameraHeightPercent {
  public:
    int minimum() const;
    int maximum() const;

    // EA's camera.
    int standard() const;

    // Options.ini's key.
    std::string_view optionsKey() const;

    // GeneralsX's key, read when the new one is not there yet.
    std::string_view oldOptionsKey() const;

    // Within the slider's range.
    int clamped(int percent) const;

    // Options.ini's text: the percent within the range; EA's camera when the text is no number.
    int parsed(std::string_view text) const;

    // GeneralsX's MaxCameraHeight as a percent of EA's MaxCameraHeight, within the range.
    int fromOldMaxCameraHeight(float oldMaxCameraHeight, float eaMaxCameraHeight) const;

    // What EA's height is multiplied by.
    float heightScale(int percent) const;
};
