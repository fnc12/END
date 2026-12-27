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
#include <span>
#include <vector>

// The TrueType 'gasp' table: for each range of pixel sizes, how the font wants to be rasterized. GDI follows it when
// a font is created with ANTIALIASED_QUALITY: Arial is drawn black and white (hinted, no grey pixels) from 9 to 17
// pixels per em and antialiased outside that range, Arial Bold antialiased from 11 pixels per em. FontCharsClass draws
// with FreeType outside Windows and asks this table the same question so the text comes out the same.
class TrueTypeGaspTable {
  public:
    // An empty or malformed table has no ranges: every size is antialiased, which is FreeType's default.
    explicit TrueTypeGaspTable(std::span<const std::uint8_t> tableBytes);

    bool isAntialiased(int pixelsPerEm) const;

  private:
    struct Range {
        int maximumPixelsPerEm = 0;
        std::uint16_t behavior = 0;
    };

    std::vector<Range> ranges;
};
