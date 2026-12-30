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

#include "GameClient/CrtPowerOffCurve.h"

#include <algorithm>

namespace {
    // The parts of the switch-off, as parts of its duration: the picture collapses into the line until the first, the
    // line shrinks into the centre while the star grows until the second, then the star shrinks and fades.
    constexpr float lineEnd = 0.3f;
    constexpr float pointEnd = 0.55f;

    // The picture's width when it has become the line: a CRT's line is a little narrower than the picture.
    constexpr float lineWidth = 0.95f;

    float progress(float seconds, float start, float end) {
        return std::clamp((seconds - start) / (end - start), 0.0f, 1.0f);
    }

    float smoothStep(float value) {
        return value * value * (3.0f - 2.0f * value);
    }
}

CrtPowerOffCurve::CrtPowerOffCurve(float durationSeconds) : duration(std::max(durationSeconds, 0.001f)) {}

float CrtPowerOffCurve::durationSeconds() const {
    return this->duration;
}

CrtPowerOffFrame CrtPowerOffCurve::frameAt(float seconds) const {
    const float time = std::clamp(seconds / this->duration, 0.0f, 1.0f);
    CrtPowerOffFrame frame;
    if (time < lineEnd) {
        // The beam's sweep collapses: the picture's height falls ever faster, the picture brightens and whitens.
        const float collapse = progress(time, 0.0f, lineEnd);
        const float squeeze = collapse * collapse;
        frame.verticalScale = 1.0f - (1.0f - lineScale) * squeeze;
        frame.horizontalScale = 1.0f - (1.0f - lineWidth) * collapse;
        // The picture keeps its colours at first and burns white only as it becomes the line.
        frame.brightness = 1.0f + (lineBrightness - 1.0f) * squeeze;
        frame.whiteness = squeeze * collapse;
        return frame;
    }
    if (time < pointEnd) {
        // The line shrinks into the centre ever faster; the star grows there.
        const float shrink = progress(time, lineEnd, pointEnd);
        frame.verticalScale = lineScale;
        frame.horizontalScale = lineWidth * (1.0f - shrink * shrink);
        frame.brightness = lineBrightness;
        frame.whiteness = 1.0f;
        frame.starSize = largestStarSize * smoothStep(shrink);
        frame.starOpacity = smoothStep(shrink);
        return frame;
    }
    // Only the star: it shrinks into the centre and dissolves.
    const float fade = progress(time, pointEnd, 1.0f);
    frame.verticalScale = 0.0f;
    frame.horizontalScale = 0.0f;
    frame.brightness = lineBrightness;
    frame.whiteness = 1.0f;
    frame.starSize = largestStarSize * (1.0f - fade);
    frame.starOpacity = (1.0f - fade) * (1.0f - fade);
    return frame;
}

bool CrtPowerOffCurve::finishedAt(float seconds) const {
    return seconds >= this->duration;
}
