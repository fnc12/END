/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

// GeneralsX @feature fnc12 16/12/2026 The map dialog's preview made sharp (the owner's report of 16/12/2026: "like a
// 64 x 64 picture blurred over a big area"). EA's previews (<map>.tga, WorldBuilder's MapPreview) are 128 x 128 and
// already blurred over 3 x 3 pixels; the dialog draws them about 530 pixels wide at 1920 x 1080, so the card's bilinear
// filter smeared each pixel over four. The game cannot render an EA map's preview again from its terrain (that needs
// the terrain textures the editor reads), so a small preview is enlarged once, when the game copies it to the user's
// MapPreviews folder: Catmull-Rom (bicubic) to at least 512 pixels, then an unsharp mask, so the card only scales it a
// little. END's maps carry a 512 x 512 preview of their own (the editor's map_preview.h) and are left as they are.
// Standalone (no engine types): Tests/Catch2/map_preview_upscaler_tests.cpp.

#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "GameClient/MapPreviewPicture.h"

class MapPreviewUpscaler {
  public:
    // The size a preview is enlarged to (its longer side, at least).
    static constexpr int targetSize = 512;

    // The preview to write: a smaller TGA enlarged and sharpened, as an uncompressed 32-bit TGA; the bytes as they
    // are when the preview is big enough or not a TGA this reads.
    std::string upscaled(std::string_view tgaBytes) const;

    // An uncompressed or run-length encoded true color TGA (types 2 and 10, 24 or 32 bits per pixel), any origin.
    std::optional<MapPreviewPicture> decode(std::string_view tgaBytes) const;

    // Type 2, 32 bits, origin bottom left, the TGA 2 footer: the layout of the previews the game ships.
    std::string encode(const MapPreviewPicture& picture) const;

    // Enlarged by a whole factor (the smallest that reaches targetSize), bicubic, then sharpened.
    MapPreviewPicture enlarged(const MapPreviewPicture& picture) const;

  private:
    MapPreviewPicture resampled(const MapPreviewPicture& picture, int width, int height) const;

    MapPreviewPicture sharpened(const MapPreviewPicture& picture) const;
};
