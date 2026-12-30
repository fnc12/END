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

#include "GameClient/CrtPowerOffStar.h"

#include <algorithm>
#include <cmath>

namespace {
    // How fast the brightness falls away from the rays: the larger, the thinner the rays.
    constexpr float raySharpness = 40.0f;

    // The round glow in the centre: its brightness and how fast it falls.
    constexpr float coreBrightness = 0.6f;
    constexpr float coreSharpness = 30.0f;
}

float CrtPowerOffStar::intensityAt(float x, float y) const {
    const float distanceX = std::min(std::fabs(x), 1.0f);
    const float distanceY = std::min(std::fabs(y), 1.0f);
    // 1 on the axes, 0 beyond the hyperbola |x * y| = 1 / raySharpness.
    const float ray = std::max(0.0f, 1.0f - distanceX * distanceY * raySharpness);
    // The rays fade out towards the square's edges.
    const float edgeFade = (1.0f - distanceX) * (1.0f - distanceX) * (1.0f - distanceY) * (1.0f - distanceY);
    const float core = coreBrightness * std::exp(-(distanceX * distanceX + distanceY * distanceY) * coreSharpness);
    return std::clamp(ray * ray * edgeFade + core, 0.0f, 1.0f);
}
