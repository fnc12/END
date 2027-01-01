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

#include "GameClient/CameraZoomOut.h"

#include <algorithm>
#include <limits>

namespace {
    // The view keeps clear of the map's edge: the ground there is not at the camera pivot's height and the border fades
    // to black, so at the exact limit the far corners of the view showed black (gui-sandbox, Tournament Desert).
    constexpr float edgeMarginScale = 0.85f;

    // The camera height at which a view side that moves this far per unit of height reaches the map's edge this far
    // away; no limit when the side does not move out.
    float sideHeightLimit(float footprintPerHeight, float roomToMapEdge) {
        if (footprintPerHeight <= 0.0f) {
            return std::numeric_limits<float>::infinity();
        }
        return std::max(roomToMapEdge, 0.0f) / footprintPerHeight;
    }
}

float CameraZoomOut::mapHeightLimit(const GroundRectangle& footprintPerHeight,
                                    const GroundRectangle& playableArea,
                                    const GroundRectangle& mapArea) const {
    const float middleX = (playableArea.left + playableArea.right) * 0.5f;
    const float middleY = (playableArea.bottom + playableArea.top) * 0.5f;
    float limit = sideHeightLimit(footprintPerHeight.right, mapArea.right - middleX);
    limit = std::min(limit, sideHeightLimit(-footprintPerHeight.left, middleX - mapArea.left));
    limit = std::min(limit, sideHeightLimit(footprintPerHeight.top, mapArea.top - middleY));
    limit = std::min(limit, sideHeightLimit(-footprintPerHeight.bottom, middleY - mapArea.bottom));
    return limit * edgeMarginScale;
}

float CameraZoomOut::playerMaxHeight(float eaMaxHeight, float heightScale, float mapHeightLimit) const {
    const float wantedHeight = eaMaxHeight * std::max(heightScale, 1.0f);
    return std::max(eaMaxHeight, std::min(wantedHeight, mapHeightLimit));
}

float CameraZoomOut::scrollSpeedFactor(float height, float eaMaxHeight) const {
    if (eaMaxHeight <= 0.0f || height <= eaMaxHeight) {
        return 1.0f;
    }
    return height / eaMaxHeight;
}
