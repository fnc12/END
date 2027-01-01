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
// the player's setting (GameClient/CameraHeightPercent.h) raises the limit. Above EA's height the camera goes only where
// its whole view stays on the playable area (the shroud draws the border around it black), so no black past the map's
// edge shows at any side of the map: the higher the camera, the smaller the area it moves in, and the highest camera is
// where that area shrinks to a point. Big maps let the camera higher than small ones.
// Standalone (no engine types): Tests/Catch2/camera_zoom_out_tests.cpp.

#pragma once

#include "GameClient/GroundRectangle.h"

class CameraZoomOut {
  public:
    // Where the camera pivot may go at this height. Up to EA's height: EA's camera area. Above: EA's area at EA's
    // height, narrowed on each side so that the view keeps clear of the map's edge, with a margin that grows from none
    // at EA's height to 15% of the view at the highest camera. footprintPerHeight: the ground the view sees around its
    // pivot, for a camera one unit above the ground (it grows with the height). eaCameraArea: EA's camera area at EA's
    // height. mapArea: the part of the map the view may show, the playable area. Above the map's limit the area is the
    // point it shrank to.
    GroundRectangle cameraArea(const GroundRectangle& footprintPerHeight,
                               float height,
                               float eaMaxHeight,
                               const GroundRectangle& eaCameraArea,
                               const GroundRectangle& mapArea) const;

    // The highest camera whose cameraArea is not empty. Infinity when no side of the view limits it; below EA's height
    // when even EA's camera sees past the map's edge.
    float mapHeightLimit(const GroundRectangle& footprintPerHeight,
                         float eaMaxHeight,
                         const GroundRectangle& eaCameraArea,
                         const GroundRectangle& mapArea) const;

    // The player's highest camera: EA's height times the player's scale, no higher than the map's limit, and never
    // lower than EA's height.
    float playerMaxHeight(float eaMaxHeight, float heightScale, float mapHeightLimit) const;

    // How much faster the map scrolls at this camera height: as EA up to EA's height, then as much more as the camera is
    // higher, so the ground moves across the screen as fast as from EA's height.
    float scrollSpeedFactor(float height, float eaMaxHeight) const;
};
