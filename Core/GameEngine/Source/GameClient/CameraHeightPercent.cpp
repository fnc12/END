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

#include "GameClient/CameraHeightPercent.h"

#include <algorithm>
#include <charconv>
#include <cmath>

namespace {
    constexpr int minimumPercent = 100;
    constexpr int maximumPercent = 500;
}

int CameraHeightPercent::minimum() const {
    return minimumPercent;
}

int CameraHeightPercent::maximum() const {
    return maximumPercent;
}

int CameraHeightPercent::standard() const {
    return minimumPercent;
}

std::string_view CameraHeightPercent::optionsKey() const {
    return "CameraHeightPercent";
}

std::string_view CameraHeightPercent::oldOptionsKey() const {
    return "MaxCameraHeight";
}

int CameraHeightPercent::clamped(int percent) const {
    return std::clamp(percent, minimumPercent, maximumPercent);
}

int CameraHeightPercent::parsed(std::string_view text) const {
    while (!text.empty() && text.front() == ' ') {
        text.remove_prefix(1);
    }
    int percent = 0;
    const std::from_chars_result result = std::from_chars(text.data(), text.data() + text.size(), percent);
    if (result.ec != std::errc()) {
        return this->standard();
    }
    return this->clamped(percent);
}

int CameraHeightPercent::fromOldMaxCameraHeight(float oldMaxCameraHeight, float eaMaxCameraHeight) const {
    if (!std::isfinite(oldMaxCameraHeight) || !std::isfinite(eaMaxCameraHeight) || eaMaxCameraHeight <= 0.0f) {
        return this->standard();
    }
    const float percent = oldMaxCameraHeight / eaMaxCameraHeight * 100.0f;
    if (percent >= static_cast<float>(maximumPercent)) {
        return maximumPercent;
    }
    if (percent <= static_cast<float>(minimumPercent)) {
        return minimumPercent;
    }
    return this->clamped(static_cast<int>(std::lround(percent)));
}

float CameraHeightPercent::heightScale(int percent) const {
    return static_cast<float>(this->clamped(percent)) / 100.0f;
}
