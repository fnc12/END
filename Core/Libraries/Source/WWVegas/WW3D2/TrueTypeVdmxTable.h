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
#include <optional>
#include <span>

// The TrueType 'VDMX' table: the ascent and descent in whole pixels of the hinted glyphs at each pixel size. GDI
// reports these as tmAscent and tmDescent, and FontCharsClass takes its line height and baseline from them. They are
// not the rounded font-wide ascender and descender: Arial at 16 pixels per em has 15 and 3 where 14.5 and 3.4 would
// round to 14 and 3, and at 15 pixels per em 14 and 3.
//
// Only a ratio record for the Windows ANSI character set that covers a square pixel (1:1, or any ratio) is used, as
// GDI does: Tahoma's single record is for the symbol set and GDI ignores it.
class TrueTypeVdmxTable {
  public:
    struct VerticalExtent {
        int ascent = 0;
        int descent = 0;
    };

    explicit TrueTypeVdmxTable(std::span<const std::uint8_t> tableBytes);

    std::optional<VerticalExtent> extentFor(int pixelsPerEm) const;

  private:
    std::optional<std::size_t> findSquarePixelGroupOffset() const;

    std::span<const std::uint8_t> tableBytes;
};
