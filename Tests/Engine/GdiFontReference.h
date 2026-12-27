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
#include <filesystem>
#include <optional>
#include <vector>

// The glyphs GDI drew on Windows 11 for one font and size, as FontCharsClass::Store_GDI_Char caches them
// (Tests/Engine/data/gdi-fonts, made by scripts/gdi-font-reference.ps1): a text file with the metrics and each glyph's
// cell width and advance, and a PNG strip with the cells side by side, one byte of coverage per pixel.
class GdiFontReference {
  public:
    struct Glyph {
        char32_t character = 0;
        int width = 0;
        int advance = 0;
        // width * height bytes, top row first.
        std::vector<std::uint8_t> coverage;
    };

    // Empty when either file is missing or malformed.
    static std::optional<GdiFontReference> load(const std::filesystem::path& metricsFile,
                                                const std::filesystem::path& stripFile);

    int pixelsPerEm = 0;
    int ascent = 0;
    int height = 0;
    int pixelOverlap = 0;
    std::vector<Glyph> glyphs;
};
