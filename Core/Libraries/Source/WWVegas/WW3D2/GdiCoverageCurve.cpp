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

#include "GdiCoverageCurve.h"

#include <array>

namespace {
    struct CoverageStep {
        std::uint8_t minimumFreetypeCoverage = 0;
        std::uint8_t gdiLevel = 0;
    };

    // Ascending; a coverage below the first step is no ink at all.
    constexpr std::array<CoverageStep, 10> coverageSteps = {{
        {27, 104},
        {42, 124},
        {56, 140},
        {72, 154},
        {87, 167},
        {103, 178},
        {131, 199},
        {145, 208},
        {178, 225},
        {209, 255},
    }};
}

std::uint8_t GdiCoverageCurve::gdiLevel(std::uint8_t freetypeCoverage) {
    std::uint8_t level = 0;
    for (const CoverageStep& step: coverageSteps) {
        if (freetypeCoverage < step.minimumFreetypeCoverage) {
            break;
        }
        level = step.gdiLevel;
    }
    return level;
}
