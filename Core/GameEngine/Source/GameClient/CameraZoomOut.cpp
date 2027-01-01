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
    // to black, so a view reaching the exact edge showed black in its far corners (gui-sandbox, Tournament Desert). The
    // margin grows from none at EA's height, where EA's camera area already keeps the view on the map, to this share of
    // the view at the highest camera.
    constexpr float edgeMargin = 0.15f;

    // How far the view's sides reach from the pivot at this height, margin included, in units of the footprint per
    // height.
    float viewReach(float height, float eaMaxHeight) {
        return (height - edgeMargin * eaMaxHeight) / (1.0f - edgeMargin);
    }

    float heightForViewReach(float reach, float eaMaxHeight) {
        return (1.0f - edgeMargin) * reach + edgeMargin * eaMaxHeight;
    }

    struct Span {
        float low = 0.0f;
        float high = 0.0f;
    };

    // Where the pivot may go along one axis: inside EA's span, and with the view's low and high sides (footprintLow and
    // footprintHigh per unit of reach, around the pivot) inside the map's span.
    Span pivotSpan(float footprintLow, float footprintHigh, float reach, Span eaSpan, Span mapSpan) {
        Span span;
        span.low = std::max(eaSpan.low, mapSpan.low - footprintLow * reach);
        span.high = std::min(eaSpan.high, mapSpan.high - footprintHigh * reach);
        if (span.low > span.high) {
            const float point = std::clamp((span.low + span.high) * 0.5f, eaSpan.low, eaSpan.high);
            span.low = point;
            span.high = point;
        }
        return span;
    }

    // The reach at which this much room runs out for a view side moving out this fast; no limit when it does not move
    // out.
    float reachLimit(float room, float footprintPerReach) {
        if (footprintPerReach <= 0.0f) {
            return std::numeric_limits<float>::infinity();
        }
        return std::max(room, 0.0f) / footprintPerReach;
    }

    // The highest reach at which pivotSpan is not empty.
    float pivotSpanReachLimit(float footprintLow, float footprintHigh, Span eaSpan, Span mapSpan) {
        float limit = reachLimit(mapSpan.high - mapSpan.low, footprintHigh - footprintLow);
        limit = std::min(limit, reachLimit(eaSpan.high - mapSpan.low, -footprintLow));
        limit = std::min(limit, reachLimit(mapSpan.high - eaSpan.low, footprintHigh));
        return limit;
    }

    Span horizontal(const GroundRectangle& area) {
        return Span{area.left, area.right};
    }

    Span vertical(const GroundRectangle& area) {
        return Span{area.bottom, area.top};
    }
}

GroundRectangle CameraZoomOut::cameraArea(const GroundRectangle& footprintPerHeight,
                                          float height,
                                          float eaMaxHeight,
                                          const GroundRectangle& eaCameraArea,
                                          const GroundRectangle& mapArea) const {
    if (height <= eaMaxHeight) {
        return eaCameraArea;
    }
    const float reach = viewReach(height, eaMaxHeight);
    const Span x = pivotSpan(footprintPerHeight.left,
                             footprintPerHeight.right,
                             reach,
                             horizontal(eaCameraArea),
                             horizontal(mapArea));
    const Span y =
        pivotSpan(footprintPerHeight.bottom, footprintPerHeight.top, reach, vertical(eaCameraArea), vertical(mapArea));
    GroundRectangle area;
    area.left = x.low;
    area.right = x.high;
    area.bottom = y.low;
    area.top = y.high;
    return area;
}

float CameraZoomOut::mapHeightLimit(const GroundRectangle& footprintPerHeight,
                                    float eaMaxHeight,
                                    const GroundRectangle& eaCameraArea,
                                    const GroundRectangle& mapArea) const {
    const float reach = std::min(pivotSpanReachLimit(footprintPerHeight.left,
                                                     footprintPerHeight.right,
                                                     horizontal(eaCameraArea),
                                                     horizontal(mapArea)),
                                 pivotSpanReachLimit(footprintPerHeight.bottom,
                                                     footprintPerHeight.top,
                                                     vertical(eaCameraArea),
                                                     vertical(mapArea)));
    return heightForViewReach(reach, eaMaxHeight);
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
