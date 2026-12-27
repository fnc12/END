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

#include "GdiStyleFontRasterizer.h"

#include "GdiCoverageCurve.h"
#include "TrueTypeGaspTable.h"
#include "TrueTypeVdmxTable.h"

#include FT_ADVANCES_H
#include FT_DRIVER_H
#include FT_MODULE_H
#include FT_TRUETYPE_TABLES_H
#include FT_TRUETYPE_TAGS_H

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace {
    // FontCharsClass::Create_GDI_Font: "always use 96" dots per inch, and "Generals" is Arial with an average
    // character width of 0.4 em.
    constexpr int dotsPerInch = 96;
    constexpr float condensedAverageWidthPerEm = 0.40f;

    struct LowercaseWeight {
        char character = 0;
        int weight = 0;
    };

    // The weights of the original OS/2 xAvgCharWidth definition (version 0 to 2): the lowercase letters and the space
    // in English text. Arial and Tahoma store the average this way; Liberation Sans stores the average of all its
    // glyphs instead (1187 where Arial has 904), which would condense "Generals" a quarter more than Windows does.
    // Recomputed from the advances, both give 904.5.
    constexpr std::array<LowercaseWeight, 27> lowercaseWeights = {{
        {'a', 64}, {'b', 14}, {'c', 27}, {'d', 35}, {'e', 100}, {'f', 20}, {'g', 14}, {'h', 42}, {'i', 63},
        {'j', 3},  {'k', 6},  {'l', 35}, {'m', 20}, {'n', 56},  {'o', 56}, {'p', 17}, {'q', 4},  {'r', 49},
        {'s', 56}, {'t', 71}, {'u', 31}, {'v', 10}, {'w', 18},  {'x', 3},  {'y', 18}, {'z', 2},  {' ', 166},
    }};

    std::vector<std::uint8_t> loadTable(FT_FaceRec& face, FT_ULong tag) {
        FT_ULong length = 0;
        if (FT_Load_Sfnt_Table(&face, tag, 0, nullptr, &length) != 0 || length == 0) {
            return {};
        }
        std::vector<std::uint8_t> bytes(length);
        if (FT_Load_Sfnt_Table(&face, tag, 0, bytes.data(), &length) != 0) {
            return {};
        }
        return bytes;
    }

    // Font units, or nothing when the face lacks one of the characters.
    std::optional<double> lowercaseAverageWidth(FT_FaceRec& face) {
        double weightedSum = 0;
        for (const LowercaseWeight& lowercaseWeight: lowercaseWeights) {
            const FT_UInt glyphIndex = FT_Get_Char_Index(&face, static_cast<FT_ULong>(lowercaseWeight.character));
            FT_Fixed advance = 0;
            if (glyphIndex == 0 || FT_Get_Advance(&face, glyphIndex, FT_LOAD_NO_SCALE, &advance) != 0) {
                return std::nullopt;
            }
            weightedSum += static_cast<double>(advance) * lowercaseWeight.weight;
        }
        return weightedSum / 1000.0;
    }

    int roundedFontUnits(long fontUnits, int pixelsPerEm, int unitsPerEm) {
        return static_cast<int>(std::floor(static_cast<double>(fontUnits) * pixelsPerEm / unitsPerEm + 0.5));
    }

    TrueTypeVdmxTable::VerticalExtent verticalExtentOf(FT_FaceRec& face, int pixelsPerEm) {
        const std::vector<std::uint8_t> vdmxBytes = loadTable(face, TTAG_VDMX);
        if (const std::optional<TrueTypeVdmxTable::VerticalExtent> extent =
                TrueTypeVdmxTable(vdmxBytes).extentFor(pixelsPerEm)) {
            return *extent;
        }
        const int unitsPerEm = std::max<int>(face.units_per_EM, 1);
        if (const TT_OS2* os2 = static_cast<const TT_OS2*>(FT_Get_Sfnt_Table(&face, FT_SFNT_OS2))) {
            return {roundedFontUnits(os2->usWinAscent, pixelsPerEm, unitsPerEm),
                    roundedFontUnits(os2->usWinDescent, pixelsPerEm, unitsPerEm)};
        }
        return {roundedFontUnits(face.ascender, pixelsPerEm, unitsPerEm),
                roundedFontUnits(-face.descender, pixelsPerEm, unitsPerEm)};
    }
}

std::optional<GdiStyleFontRasterizer> GdiStyleFontRasterizer::create(FT_FaceRec& face, int pointSize, bool condensed) {
    if (face.glyph == nullptr || !FT_IS_SCALABLE(&face)) {
        return std::nullopt;
    }
    FT_UInt interpreterVersion = TT_INTERPRETER_VERSION_35;
    FT_Property_Set(face.glyph->library, "truetype", "interpreter-version", &interpreterVersion);

    Metrics metrics;
    metrics.pixelsPerEm = static_cast<int>(FT_MulDiv(pointSize, dotsPerInch, 72));
    if (metrics.pixelsPerEm <= 0) {
        return std::nullopt;
    }

    double condensedPixelsPerEm = 0;
    if (condensed) {
        const int averageWidth = static_cast<int>(metrics.pixelsPerEm * condensedAverageWidthPerEm);
        const std::optional<double> averageWidthUnits = lowercaseAverageWidth(face);
        if (averageWidth > 0 && averageWidthUnits && *averageWidthUnits > 0) {
            condensedPixelsPerEm = averageWidth * static_cast<double>(face.units_per_EM) / *averageWidthUnits;
        }
    }
    FT_Error error = 0;
    if (condensedPixelsPerEm > 0) {
        error = FT_Set_Char_Size(&face,
                                 static_cast<FT_F26Dot6>(std::lround(condensedPixelsPerEm * 64)),
                                 static_cast<FT_F26Dot6>(metrics.pixelsPerEm) * 64,
                                 72,
                                 72);
    } else {
        error = FT_Set_Pixel_Sizes(&face, 0, static_cast<FT_UInt>(metrics.pixelsPerEm));
    }
    if (error != 0) {
        return std::nullopt;
    }

    const TrueTypeVdmxTable::VerticalExtent extent = verticalExtentOf(face, metrics.pixelsPerEm);
    // The clamps of Create_GDI_Font: a font reporting absurd metrics renders clipped instead of allocating absurd
    // glyph buffers, and the scratch bitmap is never narrower than twice the point size.
    const int maximumGlyphExtent = pointSize * 4 + 8;
    metrics.ascent = extent.ascent;
    metrics.height = std::clamp(extent.ascent + extent.descent, 1, maximumGlyphExtent);
    metrics.pixelOverlap = std::clamp(metrics.pixelsPerEm / 8, 0, 4);
    const int maximumAdvance = face.size != nullptr ? static_cast<int>(face.size->metrics.max_advance >> 6) : 0;
    metrics.cellWidthLimit = std::clamp(maximumAdvance + metrics.pixelOverlap + 1, pointSize * 2, maximumGlyphExtent);

    const std::vector<std::uint8_t> gaspBytes = loadTable(face, TTAG_gasp);
    const bool antialiased = TrueTypeGaspTable(gaspBytes).isAntialiased(metrics.pixelsPerEm);
    return GdiStyleFontRasterizer(face, metrics, antialiased, condensedPixelsPerEm);
}

GdiStyleFontRasterizer::GdiStyleFontRasterizer(FT_FaceRec& face,
                                               const Metrics& metrics,
                                               bool antialiased,
                                               double condensedPixelsPerEm) :
    face(face), fontMetrics(metrics), antialiased(antialiased), condensedPixelsPerEm(condensedPixelsPerEm) {}

const GdiStyleFontRasterizer::Metrics& GdiStyleFontRasterizer::metrics() const {
    return this->fontMetrics;
}

bool GdiStyleFontRasterizer::hasGlyph(char32_t character) const {
    return FT_Get_Char_Index(&this->face, static_cast<FT_ULong>(character)) != 0;
}

int GdiStyleFontRasterizer::advanceOf(FT_UInt glyphIndex) const {
    if (this->condensedPixelsPerEm > 0) {
        FT_Fixed advanceUnits = 0;
        if (FT_Get_Advance(&this->face, glyphIndex, FT_LOAD_NO_SCALE, &advanceUnits) != 0) {
            return 0;
        }
        const double advance = static_cast<double>(advanceUnits) * this->condensedPixelsPerEm / this->face.units_per_EM;
        return static_cast<int>(std::floor(advance + 0.5));
    }
    return static_cast<int>((this->face.glyph->advance.x + 32) >> 6);
}

GdiStyleFontRasterizer::GlyphCell GdiStyleFontRasterizer::renderGlyph(char32_t character) {
    GlyphCell cell;
    const FT_UInt glyphIndex = FT_Get_Char_Index(&this->face, static_cast<FT_ULong>(character));
    const FT_Int32 loadFlags = this->antialiased ? FT_LOAD_TARGET_NORMAL : FT_LOAD_TARGET_MONO;
    const FT_Render_Mode renderMode = this->antialiased ? FT_RENDER_MODE_NORMAL : FT_RENDER_MODE_MONO;
    if (FT_Load_Glyph(&this->face, glyphIndex, loadFlags) != 0 || FT_Render_Glyph(this->face.glyph, renderMode) != 0) {
        return cell;
    }
    const FT_GlyphSlot slot = this->face.glyph;
    const FT_Bitmap& bitmap = slot->bitmap;

    // Store_GDI_Char draws 'W' one pixel to the right and copies its advance plus PixelOverlap columns.
    const int shift = character == U'W' ? 1 : 0;
    cell.advance = this->advanceOf(glyphIndex);
    cell.width = std::clamp(cell.advance + this->fontMetrics.pixelOverlap + shift, 0, this->fontMetrics.cellWidthLimit);
    cell.coverage.assign(static_cast<std::size_t>(cell.width) * this->fontMetrics.height, 0);

    const int left = shift + slot->bitmap_left;
    const int top = this->fontMetrics.ascent - slot->bitmap_top;
    for (int row = 0; row < static_cast<int>(bitmap.rows); ++row) {
        const int y = top + row;
        if (y < 0 || y >= this->fontMetrics.height) {
            continue;
        }
        const unsigned char* sourceRow = bitmap.buffer + static_cast<std::ptrdiff_t>(row) * bitmap.pitch;
        for (int column = 0; column < static_cast<int>(bitmap.width); ++column) {
            const int x = left + column;
            if (x < 0 || x >= cell.width) {
                continue;
            }
            std::uint8_t coverage = 0;
            if (bitmap.pixel_mode == FT_PIXEL_MODE_MONO) {
                const bool ink = ((sourceRow[column >> 3] >> (7 - (column & 7))) & 1) != 0;
                coverage = ink ? 255 : 0;
            } else {
                coverage = GdiCoverageCurve::gdiLevel(sourceRow[column]);
            }
            cell.coverage.at(static_cast<std::size_t>(y) * cell.width + x) = coverage;
        }
    }
    return cell;
}
