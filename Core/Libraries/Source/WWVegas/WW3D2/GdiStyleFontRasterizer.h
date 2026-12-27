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
#include <vector>

#include <ft2build.h>
#include FT_FREETYPE_H

// Draws glyphs with FreeType the way FontCharsClass::Store_GDI_Char gets them from GDI on Windows, so text looks the
// same on every platform: the same pixel size, line height, baseline and advances, the same black and white or
// antialiased choice per size, and the same grey levels. What it reproduces, all measured against GDI on Windows 11:
//  - hinting with the classic TrueType interpreter (v35), which is what GDI runs; FreeType's default (v40) does not
//    hint horizontally and gives other advances and stems;
//  - black and white glyphs where the font's 'gasp' table asks GDI for them (TrueTypeGaspTable);
//  - tmAscent and tmDescent from the 'VDMX' table, else the rounded OS/2 winAscent and winDescent (TrueTypeVdmxTable);
//  - GDI's grey levels (GdiCoverageCurve);
//  - the "Generals" font: EA asks GDI for Arial with an average character width of 0.4 em. GDI scales the glyphs
//    horizontally to that width and advances by the unhinted widths;
//  - the cell Store_GDI_Char copies: the advance plus PixelOverlap columns (plus one for 'W', which GDI draws one
//    pixel to the right), clipped to the scratch bitmap.
class GdiStyleFontRasterizer {
  public:
    struct Metrics {
        int pixelsPerEm = 0;
        int ascent = 0;
        int height = 0;
        int pixelOverlap = 0;
        // Widest cell Store_GDI_Char can copy: the width of its scratch bitmap.
        int cellWidthLimit = 0;
    };

    struct GlyphCell {
        int width = 0;
        int advance = 0;
        // width * Metrics::height bytes, top row first: 0 is no ink, 255 full ink.
        std::vector<std::uint8_t> coverage;
    };

    // Selects the TrueType interpreter GDI matches on the face's library and sizes the face: a face has one size, so
    // it serves one rasterizer. Empty when FreeType cannot size the face.
    static std::optional<GdiStyleFontRasterizer> create(FT_FaceRec& face, int pointSize, bool condensed);

    const Metrics& metrics() const;
    bool hasGlyph(char32_t character) const;
    GlyphCell renderGlyph(char32_t character);

  private:
    GdiStyleFontRasterizer(FT_FaceRec& face, const Metrics& metrics, bool antialiased, double condensedPixelsPerEm);

    int advanceOf(FT_UInt glyphIndex) const;

    FT_FaceRec& face;
    Metrics fontMetrics;
    bool antialiased = true;
    // Horizontal pixels per em of the condensed "Generals" font, 0 when the font is not condensed.
    double condensedPixelsPerEm = 0;
};
