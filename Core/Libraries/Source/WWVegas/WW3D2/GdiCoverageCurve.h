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

#pragma once

#include <cstdint>

// The grey levels GDI writes for an antialiased glyph, as a function of the exact coverage FreeType computes for the
// same pixel. GDI samples the hinted outline on a sub-pixel grid and writes one of 16 levels (104, 124, ..., 240, 255
// out of 255), so a pixel the outline only grazes stays black and the faintest grey is already 104. FreeType gives the
// exact covered area instead. The thresholds were measured against GDI on Windows 11 (Arial, Arial Bold, Tahoma,
// 6 to 26 point, Tests/Engine/data/gdi-fonts): each one is the FreeType coverage from which GDI most often writes that
// level.
class GdiCoverageCurve {
  public:
    static std::uint8_t gdiLevel(std::uint8_t freetypeCoverage);
};
