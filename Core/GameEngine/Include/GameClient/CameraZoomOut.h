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

// How far the player's camera goes up beyond EA's height, and what that changes. EA's highest camera
// (GameData.ini MaxCameraHeight, scaled for the screen's shape) stays the start of every game and the lowest limit;
// the player's setting (GameClient/CameraHeightPercent.h) raises the limit, but only while the view over the middle of
// the map still shows map and no black void past the map's edge: big maps let the camera higher than small ones.
// Standalone (no engine types): Tests/Catch2/camera_zoom_out_tests.cpp.

#pragma once

#include "GameClient/GroundRectangle.h"

class CameraZoomOut {
  public:
    // The highest camera over the middle of the playable area whose view stays inside the whole map (the playable
    // area and the border around it), with a margin of 15% below the height at which a corner of the view reaches the
    // map's edge. footprintPerHeight: the ground the view sees around its camera target, for a camera one unit above the
    // ground (it grows with the height). Infinity when no side of the view limits it.
    float mapHeightLimit(const GroundRectangle& footprintPerHeight,
                         const GroundRectangle& playableArea,
                         const GroundRectangle& mapArea) const;

    // The player's highest camera: EA's height times the player's scale, no higher than the map's limit, and never
    // lower than EA's height.
    float playerMaxHeight(float eaMaxHeight, float heightScale, float mapHeightLimit) const;

    // How much faster the map scrolls at this camera height: as EA up to EA's height, then as much more as the camera is
    // higher, so the ground moves across the screen as fast as from EA's height.
    float scrollSpeedFactor(float height, float eaMaxHeight) const;
};
