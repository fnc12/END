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

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_adapters.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include "FontconfigTestConfiguration.h"
#include "FreetypeFace.h"
#include "GdiFontReference.h"

#include "WW3D2/FontconfigFamilyLookup.h"
#include "WW3D2/GdiStyleFontRasterizer.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <format>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <vector>

namespace {
    // Liberation Sans, the Arial stand-in the game ships (assets/fonts): every machine has it, unlike Arial.
    const std::string liberationSans = std::string(END_REPOSITORY_FONTS_DIRECTORY) + "/arial.ttf";

    bool isBlackAndWhite(const GdiStyleFontRasterizer::GlyphCell& cell) {
        return std::all_of(cell.coverage.begin(), cell.coverage.end(), [](std::uint8_t coverage) {
            return coverage == 0 || coverage == 255;
        });
    }

    // The references of data/gdi-fonts, by name without the extension, sorted.
    std::vector<std::string> referenceBaseNames(const std::filesystem::path& referenceDirectory) {
        std::vector<std::string> baseNames;
        for (const std::filesystem::directory_entry& entry: std::filesystem::directory_iterator(referenceDirectory)) {
            if (entry.path().extension() == ".txt") {
                baseNames.push_back(entry.path().stem().string());
            }
        }
        std::sort(baseNames.begin(), baseNames.end());
        return baseNames;
    }

    int inkPixels(const GdiStyleFontRasterizer::GlyphCell& cell) {
        return static_cast<int>(std::count_if(cell.coverage.begin(), cell.coverage.end(), [](std::uint8_t coverage) {
            return coverage != 0;
        }));
    }
}

TEST_CASE("GdiStyleFontRasterizer", "[create]") {
    const FreetypeFace freetypeFace(liberationSans);
    REQUIRE(freetypeFace.face() != nullptr);
    SECTION("a font of a pixel size") {
        REQUIRE(GdiStyleFontRasterizer::create(*freetypeFace.face(), 12, false).has_value());
    }
    SECTION("a point size too small for one pixel") {
        REQUIRE_FALSE(GdiStyleFontRasterizer::create(*freetypeFace.face(), 0, false).has_value());
    }
}

TEST_CASE("GdiStyleFontRasterizer", "[metrics]") {
    const FreetypeFace freetypeFace(liberationSans);
    REQUIRE(freetypeFace.face() != nullptr);
    // 12 point at 96 dots per inch is 16 pixels per em. Liberation Sans has no VDMX table, so the ascent and descent
    // are its OS/2 winAscent and winDescent (1854 and 434 of 2048) rounded: 14 and 3.
    const auto [pointSize, condensed] = GENERATE(table<int, bool>({{12, false}, {12, true}}));
    const std::optional<GdiStyleFontRasterizer> rasterizer =
        GdiStyleFontRasterizer::create(*freetypeFace.face(), pointSize, condensed);
    REQUIRE(rasterizer.has_value());
    const GdiStyleFontRasterizer::Metrics& metrics = rasterizer->metrics();
    REQUIRE(metrics.pixelsPerEm == 16);
    REQUIRE(metrics.ascent == 14);
    REQUIRE(metrics.height == 17);
    REQUIRE(metrics.pixelOverlap == 2);
    REQUIRE(metrics.cellWidthLimit >= pointSize * 2);
    REQUIRE(metrics.cellWidthLimit <= pointSize * 4 + 8);
}

TEST_CASE("GdiStyleFontRasterizer", "[hasGlyph]") {
    const FreetypeFace freetypeFace(liberationSans);
    REQUIRE(freetypeFace.face() != nullptr);
    const std::optional<GdiStyleFontRasterizer> rasterizer =
        GdiStyleFontRasterizer::create(*freetypeFace.face(), 12, false);
    REQUIRE(rasterizer.has_value());
    SECTION("Latin and Cyrillic") {
        REQUIRE(rasterizer->hasGlyph(U'x'));
        REQUIRE(rasterizer->hasGlyph(U'Ж'));
    }
    SECTION("a character the font lacks") {
        REQUIRE_FALSE(rasterizer->hasGlyph(U'\U0001F600'));
    }
}

TEST_CASE("GdiStyleFontRasterizer", "[renderGlyph]") {
    const FreetypeFace freetypeFace(liberationSans);
    REQUIRE(freetypeFace.face() != nullptr);
    SECTION("black and white where the gasp table asks for it") {
        // Liberation Sans, like Arial, is black and white from 9 to 17 pixels per em: 12 point is 16.
        std::optional<GdiStyleFontRasterizer> rasterizer =
            GdiStyleFontRasterizer::create(*freetypeFace.face(), 12, false);
        REQUIRE(rasterizer.has_value());
        const GdiStyleFontRasterizer::GlyphCell cell = rasterizer->renderGlyph(U'a');
        REQUIRE(cell.width == cell.advance + rasterizer->metrics().pixelOverlap);
        REQUIRE(cell.coverage.size() == static_cast<std::size_t>(cell.width * rasterizer->metrics().height));
        REQUIRE(inkPixels(cell) > 0);
        REQUIRE(isBlackAndWhite(cell));
    }
    SECTION("GDI's grey levels elsewhere") {
        std::optional<GdiStyleFontRasterizer> rasterizer =
            GdiStyleFontRasterizer::create(*freetypeFace.face(), 20, false);
        REQUIRE(rasterizer.has_value());
        const GdiStyleFontRasterizer::GlyphCell cell = rasterizer->renderGlyph(U'o');
        REQUIRE_FALSE(isBlackAndWhite(cell));
        const std::set<int> gdiLevels = {0, 104, 124, 140, 154, 167, 178, 199, 208, 225, 255};
        for (const std::uint8_t coverage: cell.coverage) {
            REQUIRE(gdiLevels.count(coverage) == 1);
        }
    }
    SECTION("'W' one pixel to the right, as Store_GDI_Char draws it") {
        std::optional<GdiStyleFontRasterizer> rasterizer =
            GdiStyleFontRasterizer::create(*freetypeFace.face(), 12, false);
        REQUIRE(rasterizer.has_value());
        const GdiStyleFontRasterizer::GlyphCell cell = rasterizer->renderGlyph(U'W');
        REQUIRE(cell.width == cell.advance + rasterizer->metrics().pixelOverlap + 1);
        for (int row = 0; row < rasterizer->metrics().height; ++row) {
            REQUIRE(cell.coverage.at(static_cast<std::size_t>(row) * cell.width) == 0);
        }
    }
    SECTION("the condensed \"Generals\" font advances by its unhinted widths, 0.4 em on average") {
        // A face has one size, so each rasterizer gets its own face.
        const FreetypeFace condensedFace(liberationSans);
        REQUIRE(condensedFace.face() != nullptr);
        std::optional<GdiStyleFontRasterizer> regular = GdiStyleFontRasterizer::create(*freetypeFace.face(), 12, false);
        std::optional<GdiStyleFontRasterizer> condensed =
            GdiStyleFontRasterizer::create(*condensedFace.face(), 12, true);
        REQUIRE(regular.has_value());
        REQUIRE(condensed.has_value());
        // 6 pixels of average width for 904.5 font units: 13.6 pixels per em. 'n' is 1139 of 2048 units, 7.56
        // pixels, 'm' 1706, 11.33 pixels; hinted at 16 pixels per em they are 8 and 13.
        REQUIRE(condensed->renderGlyph(U'n').advance == 8);
        REQUIRE(condensed->renderGlyph(U'm').advance == 11);
        REQUIRE(regular->renderGlyph(U'm').advance == 13);
    }
}

// Against what GDI drew on Windows 11 (Tests/Engine/data/gdi-fonts), with the installed font of the same family. The
// font files differ between systems (macOS ships Arial 5.01, Windows 11 Arial 7.07) and GDI's grey levels come from
// its own rasterizer, so a few pixels may differ; the metrics must not.
TEST_CASE("GdiStyleFontRasterizer draws as GDI does", "[renderGlyph][metrics]") {
    const std::filesystem::path referenceDirectory = std::filesystem::path(END_TEST_DATA_DIRECTORY) / "gdi-fonts";
    const std::string baseName = GENERATE_REF(from_range(referenceBaseNames(referenceDirectory)));
    // "<font>-<regular|bold>-<point size>": "Generals" is Arial condensed, as Create_GDI_Font makes it.
    const std::size_t firstDash = baseName.find('-');
    const std::size_t lastDash = baseName.rfind('-');
    REQUIRE(firstDash != std::string::npos);
    REQUIRE(lastDash > firstDash);
    const std::string font = baseName.substr(0, firstDash);
    const bool bold = baseName.substr(firstDash + 1, lastDash - firstDash - 1) == "bold";
    const int pointSize = std::stoi(baseName.substr(lastDash + 1));
    const bool condensed = font == "Generals";
    const std::string family = condensed ? "Arial" : font;

    const FontconfigTestConfiguration fontconfigTestConfiguration;
    const std::optional<std::string> fontFile = FontconfigFamilyLookup().findFontFile(family, bold);
    if (!fontFile) {
        SKIP(std::format("{} is not installed", family));
    }
    const std::optional<GdiFontReference> reference =
        GdiFontReference::load(referenceDirectory / (baseName + ".txt"), referenceDirectory / (baseName + ".png"));
    REQUIRE(reference.has_value());

    const FreetypeFace freetypeFace(*fontFile);
    REQUIRE(freetypeFace.face() != nullptr);
    std::optional<GdiStyleFontRasterizer> rasterizer =
        GdiStyleFontRasterizer::create(*freetypeFace.face(), pointSize, condensed);
    REQUIRE(rasterizer.has_value());
    INFO(baseName << " from " << *fontFile);
    REQUIRE(rasterizer->metrics().pixelsPerEm == reference->pixelsPerEm);
    REQUIRE(rasterizer->metrics().ascent == reference->ascent);
    REQUIRE(rasterizer->metrics().height == reference->height);
    REQUIRE(rasterizer->metrics().pixelOverlap == reference->pixelOverlap);

    int advanceMismatches = 0;
    int referenceInk = 0;
    int inkMismatches = 0;
    int levelDifference = 0;
    for (const GdiFontReference::Glyph& glyph: reference->glyphs) {
        const GdiStyleFontRasterizer::GlyphCell cell = rasterizer->renderGlyph(glyph.character);
        if (cell.advance != glyph.advance || cell.width != glyph.width) {
            ++advanceMismatches;
            continue;
        }
        for (std::size_t index = 0; index < glyph.coverage.size(); ++index) {
            const std::uint8_t expected = glyph.coverage.at(index);
            const std::uint8_t actual = cell.coverage.at(index);
            referenceInk += expected != 0 ? 1 : 0;
            inkMismatches += (expected != 0) != (actual != 0) ? 1 : 0;
            // FontCharsClass::Blit_Char keeps the top four bits as the texel's alpha.
            levelDifference += std::abs((expected >> 4) - (actual >> 4));
        }
    }
    const int glyphCount = static_cast<int>(reference->glyphs.size());
    INFO(std::format("advances off: {} of {} glyphs; ink off: {} of {} pixels; alpha steps off: {}",
                     advanceMismatches,
                     glyphCount,
                     inkMismatches,
                     referenceInk,
                     levelDifference));
    // Measured with Arial 5.01 and Tahoma 5.01 of macOS 26: at most 5 advances of 162 (Arial Bold condensed at 8 and 9
    // point), 2.9% of the ink and one alpha step per 3 ink pixels; the bounds leave room for other versions of the fonts.
    REQUIRE(advanceMismatches * 100 <= glyphCount * 4);
    REQUIRE(inkMismatches * 100 <= referenceInk * 4);
    REQUIRE(levelDifference * 100 <= referenceInk * 40);
}
