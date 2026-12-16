// GeneralsX @feature fnc12 16/12/2026 The map dialog's preview made sharp (Core/GameEngine/Include/GameClient/
// MapPreviewUpscaler.h): EA's 128 x 128 previews are enlarged to 512 x 512 once, END's 512 x 512 ones stay as they are.
#include <catch2/catch_all.hpp>

#include "GameClient/MapPreviewUpscaler.h"

#include <cstdlib>

namespace {
    // A picture whose left half is dark and right half light: a sharp edge in the middle.
    MapPreviewPicture halves(int size) {
        MapPreviewPicture picture;
        picture.width = size;
        picture.height = size;
        picture.rgba.resize(std::size_t(size) * std::size_t(size) * 4);
        for (int row = 0; row < size; ++row) {
            for (int column = 0; column < size; ++column) {
                const std::size_t index = (std::size_t(row) * std::size_t(size) + std::size_t(column)) * 4;
                const std::uint8_t value = column < size / 2 ? 40 : 200;
                picture.rgba.at(index) = value;
                picture.rgba.at(index + 1) = value;
                picture.rgba.at(index + 2) = std::uint8_t(row);  // tells the rows apart
                picture.rgba.at(index + 3) = 255;
            }
        }
        return picture;
    }

    // A TGA as WorldBuilder writes one: 24 bits, the rows from the top (descriptor bit 5), run-length encoded when
    // `runLength`.
    std::string worldBuilderTga(const MapPreviewPicture& picture, bool runLength) {
        std::string bytes(18, '\0');
        bytes.at(2) = runLength ? 10 : 2;
        bytes.at(12) = char(picture.width & 0xFF);
        bytes.at(13) = char(picture.width >> 8);
        bytes.at(14) = char(picture.height & 0xFF);
        bytes.at(15) = char(picture.height >> 8);
        bytes.at(16) = 24;
        bytes.at(17) = 0x20;
        for (int fileRow = 0; fileRow < picture.height; ++fileRow) {
            const int row = picture.height - 1 - fileRow;
            for (int column = 0; column < picture.width; ++column) {
                const std::size_t index = (std::size_t(row) * std::size_t(picture.width) + std::size_t(column)) * 4;
                if (runLength) {
                    bytes.push_back(char(0));  // a raw packet of one pixel
                }
                bytes.push_back(char(picture.rgba.at(index + 2)));
                bytes.push_back(char(picture.rgba.at(index + 1)));
                bytes.push_back(char(picture.rgba.at(index)));
            }
        }
        return bytes;
    }
}

TEST_CASE("Map preview upscaler: reads WorldBuilder's TGAs, raw and run-length encoded, rows from the top") {
    const MapPreviewUpscaler mapPreviewUpscaler;
    const MapPreviewPicture picture = halves(8);
    for (const bool runLength: {false, true}) {
        CAPTURE(runLength);
        const std::optional<MapPreviewPicture> decoded = mapPreviewUpscaler.decode(worldBuilderTga(picture, runLength));
        REQUIRE(decoded);
        CHECK(*decoded == picture);
    }
    // A run of four pixels.
    std::string runs(18, '\0');
    runs.at(2) = 10;
    runs.at(12) = 4;
    runs.at(14) = 1;
    runs.at(16) = 32;
    runs += std::string("\x83\x01\x02\x03\x04", 5);
    const std::optional<MapPreviewPicture> decoded = mapPreviewUpscaler.decode(runs);
    REQUIRE(decoded);
    CHECK(decoded->rgba == std::vector<std::uint8_t>{3, 2, 1, 4, 3, 2, 1, 4, 3, 2, 1, 4, 3, 2, 1, 4});
    CHECK_FALSE(mapPreviewUpscaler.decode("not a picture"));
}

TEST_CASE("Map preview upscaler: encode and decode give the picture back") {
    const MapPreviewUpscaler mapPreviewUpscaler;
    const MapPreviewPicture picture = halves(6);
    const std::string bytes = mapPreviewUpscaler.encode(picture);
    CHECK(bytes.size() == 18 + 6 * 6 * 4 + 26);
    const std::optional<MapPreviewPicture> decoded = mapPreviewUpscaler.decode(bytes);
    REQUIRE(decoded);
    CHECK(*decoded == picture);
}

TEST_CASE("Map preview upscaler: EA's 128 x 128 preview becomes 512 x 512 with its edges kept sharp") {
    const MapPreviewUpscaler mapPreviewUpscaler;
    const MapPreviewPicture picture = halves(128);
    const std::string upscaled = mapPreviewUpscaler.upscaled(worldBuilderTga(picture, false));
    const std::optional<MapPreviewPicture> enlarged = mapPreviewUpscaler.decode(upscaled);
    REQUIRE(enlarged);
    CHECK(enlarged->width == 512);
    CHECK(enlarged->height == 512);
    const auto red = [&](int column, int row) {
        return int(enlarged->rgba.at((std::size_t(row) * 512 + std::size_t(column)) * 4));
    };
    // Away from the edge the colors stay; the edge (between pixels 255 and 256) goes from dark to light within a
    // few pixels, not over the 4 x 4 of a bilinear enlargement's ramp, and the rows keep their order.
    CHECK(std::abs(red(100, 200) - 40) <= 2);
    CHECK(std::abs(red(400, 200) - 200) <= 2);
    CHECK(red(252, 200) <= 45);
    CHECK(red(259, 200) >= 195);
    CHECK(enlarged->rgba.at((std::size_t(400) * 512 + 100) * 4 + 2) >
          enlarged->rgba.at((std::size_t(100) * 512 + 100) * 4 + 2));
    CHECK(enlarged->rgba.at(3) == 255);
}

TEST_CASE("Map preview upscaler: a preview of 512 pixels or more, or bytes that are no TGA, stay as they are") {
    const MapPreviewUpscaler mapPreviewUpscaler;
    const std::string big = mapPreviewUpscaler.encode(halves(512));
    CHECK(mapPreviewUpscaler.upscaled(big) == big);
    CHECK(mapPreviewUpscaler.upscaled("not a picture") == "not a picture");
}
