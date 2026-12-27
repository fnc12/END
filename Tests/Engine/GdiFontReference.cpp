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

#include "GdiFontReference.h"

#include <fstream>
#include <memory>
#include <sstream>
#include <string>

#include <stb_image.h>

namespace {
    struct StbImageDeleter {
        void operator()(unsigned char* pixels) const {
            stbi_image_free(pixels);
        }
    };
}

std::optional<GdiFontReference> GdiFontReference::load(const std::filesystem::path& metricsFile,
                                                       const std::filesystem::path& stripFile) {
    std::ifstream metricsStream(metricsFile);
    if (!metricsStream) {
        return std::nullopt;
    }
    GdiFontReference reference;
    std::string line;
    while (std::getline(metricsStream, line)) {
        std::istringstream lineStream(line);
        std::string key;
        lineStream >> key;
        if (key == "pixelsPerEm") {
            lineStream >> reference.pixelsPerEm;
        } else if (key == "ascent") {
            lineStream >> reference.ascent;
        } else if (key == "height") {
            lineStream >> reference.height;
        } else if (key == "pixelOverlap") {
            lineStream >> reference.pixelOverlap;
        } else if (key == "glyph") {
            std::uint32_t character = 0;
            Glyph glyph;
            lineStream >> character >> glyph.width >> glyph.advance;
            glyph.character = static_cast<char32_t>(character);
            reference.glyphs.push_back(std::move(glyph));
        }
    }

    int stripWidth = 0;
    int stripHeight = 0;
    int channels = 0;
    const std::string stripPath = stripFile.string();
    const std::unique_ptr<unsigned char, StbImageDeleter> pixels(
        stbi_load(stripPath.c_str(), &stripWidth, &stripHeight, &channels, 1));
    if (!pixels || stripHeight != reference.height) {
        return std::nullopt;
    }
    int left = 0;
    for (Glyph& glyph: reference.glyphs) {
        if (left + glyph.width > stripWidth) {
            return std::nullopt;
        }
        glyph.coverage.resize(static_cast<std::size_t>(glyph.width) * reference.height);
        for (int row = 0; row < reference.height; ++row) {
            for (int column = 0; column < glyph.width; ++column) {
                glyph.coverage.at(static_cast<std::size_t>(row) * glyph.width + column) =
                    pixels.get()[static_cast<std::size_t>(row) * stripWidth + left + column];
            }
        }
        left += glyph.width;
    }
    return reference;
}
