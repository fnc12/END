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

// GeneralsX @feature fnc12 16/12/2026 The map dialog's preview made sharp (GameClient/MapPreviewUpscaler.h).

#include "GameClient/MapPreviewUpscaler.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace {
    constexpr std::size_t tgaHeaderSize = 18;

    int readShort(std::string_view bytes, std::size_t offset) {
        return static_cast<std::uint8_t>(bytes.at(offset)) | (static_cast<std::uint8_t>(bytes.at(offset + 1)) << 8);
    }

    // The Catmull-Rom weights of the four samples around a point a fraction `t` past the second one.
    std::array<float, 4> cubicWeights(float t) {
        const float t2 = t * t;
        const float t3 = t2 * t;
        return {-0.5f * t3 + t2 - 0.5f * t,
                1.5f * t3 - 2.5f * t2 + 1.0f,
                -1.5f * t3 + 2.0f * t2 + 0.5f * t,
                0.5f * t3 - 0.5f * t2};
    }
}

std::string MapPreviewUpscaler::upscaled(std::string_view tgaBytes) const {
    const std::optional<MapPreviewPicture> picture = this->decode(tgaBytes);
    if (!picture || std::max(picture->width, picture->height) >= targetSize) {
        return std::string(tgaBytes);
    }
    return this->encode(this->enlarged(*picture));
}

std::optional<MapPreviewPicture> MapPreviewUpscaler::decode(std::string_view tgaBytes) const {
    if (tgaBytes.size() < tgaHeaderSize) {
        return std::nullopt;
    }
    const std::size_t idLength = static_cast<std::uint8_t>(tgaBytes.at(0));
    const int colorMapType = static_cast<std::uint8_t>(tgaBytes.at(1));
    const int imageType = static_cast<std::uint8_t>(tgaBytes.at(2));
    const int bitsPerPixel = static_cast<std::uint8_t>(tgaBytes.at(16));
    const int descriptor = static_cast<std::uint8_t>(tgaBytes.at(17));
    MapPreviewPicture picture;
    picture.width = readShort(tgaBytes, 12);
    picture.height = readShort(tgaBytes, 14);
    if (colorMapType != 0 || (imageType != 2 && imageType != 10) || (bitsPerPixel != 24 && bitsPerPixel != 32) ||
        picture.width <= 0 || picture.height <= 0) {
        return std::nullopt;
    }
    const std::size_t bytesPerPixel = static_cast<std::size_t>(bitsPerPixel / 8);
    const std::size_t pixelCount = static_cast<std::size_t>(picture.width) * static_cast<std::size_t>(picture.height);
    // The pixels in the file's order, BGR(A).
    std::vector<std::uint8_t> filePixels;
    filePixels.reserve(pixelCount * bytesPerPixel);
    std::size_t offset = tgaHeaderSize + idLength;
    if (imageType == 2) {
        if (tgaBytes.size() < offset + pixelCount * bytesPerPixel) {
            return std::nullopt;
        }
        filePixels.assign(tgaBytes.begin() + offset, tgaBytes.begin() + offset + pixelCount * bytesPerPixel);
    } else {
        while (filePixels.size() < pixelCount * bytesPerPixel) {
            if (offset >= tgaBytes.size()) {
                return std::nullopt;
            }
            const int packet = static_cast<std::uint8_t>(tgaBytes.at(offset++));
            const std::size_t count = static_cast<std::size_t>((packet & 0x7F) + 1);
            const bool repeated = (packet & 0x80) != 0;
            const std::size_t literalBytes = repeated ? bytesPerPixel : count * bytesPerPixel;
            if (tgaBytes.size() < offset + literalBytes) {
                return std::nullopt;
            }
            for (std::size_t index = 0; index < count; ++index) {
                const std::size_t source = repeated ? offset : offset + index * bytesPerPixel;
                filePixels.insert(filePixels.end(),
                                  tgaBytes.begin() + source,
                                  tgaBytes.begin() + source + bytesPerPixel);
            }
            offset += literalBytes;
        }
        filePixels.resize(pixelCount * bytesPerPixel);
    }
    const bool topToBottom = (descriptor & 0x20) != 0;
    const bool rightToLeft = (descriptor & 0x10) != 0;
    picture.rgba.assign(pixelCount * 4, 255);
    for (int fileRow = 0; fileRow < picture.height; ++fileRow) {
        const int row = topToBottom ? picture.height - 1 - fileRow : fileRow;
        for (int fileColumn = 0; fileColumn < picture.width; ++fileColumn) {
            const int column = rightToLeft ? picture.width - 1 - fileColumn : fileColumn;
            const std::size_t source = (static_cast<std::size_t>(fileRow) * static_cast<std::size_t>(picture.width) +
                                        static_cast<std::size_t>(fileColumn)) *
                                       bytesPerPixel;
            const std::size_t target = (static_cast<std::size_t>(row) * static_cast<std::size_t>(picture.width) +
                                        static_cast<std::size_t>(column)) *
                                       4;
            picture.rgba.at(target) = filePixels.at(source + 2);
            picture.rgba.at(target + 1) = filePixels.at(source + 1);
            picture.rgba.at(target + 2) = filePixels.at(source);
            if (bytesPerPixel == 4) {
                picture.rgba.at(target + 3) = filePixels.at(source + 3);
            }
        }
    }
    return picture;
}

std::string MapPreviewUpscaler::encode(const MapPreviewPicture& picture) const {
    std::string bytes(tgaHeaderSize, '\0');
    bytes.at(2) = 2;
    bytes.at(12) = static_cast<char>(picture.width & 0xFF);
    bytes.at(13) = static_cast<char>(picture.width >> 8);
    bytes.at(14) = static_cast<char>(picture.height & 0xFF);
    bytes.at(15) = static_cast<char>(picture.height >> 8);
    bytes.at(16) = 32;
    bytes.at(17) = 8;  // 8 bits of alpha, origin bottom left
    bytes.reserve(bytes.size() + picture.rgba.size() + 26);
    for (std::size_t index = 0; index + 3 < picture.rgba.size(); index += 4) {
        bytes.push_back(static_cast<char>(picture.rgba.at(index + 2)));
        bytes.push_back(static_cast<char>(picture.rgba.at(index + 1)));
        bytes.push_back(static_cast<char>(picture.rgba.at(index)));
        bytes.push_back(static_cast<char>(picture.rgba.at(index + 3)));
    }
    bytes.append(8, '\0');  // no extension or developer area
    bytes.append("TRUEVISION-XFILE.");
    bytes.push_back('\0');
    return bytes;
}

MapPreviewPicture MapPreviewUpscaler::enlarged(const MapPreviewPicture& picture) const {
    const int longerSide = std::max(1, std::max(picture.width, picture.height));
    const int factor = std::max(1, (targetSize + longerSide - 1) / longerSide);
    if (factor == 1) {
        return picture;
    }
    return this->sharpened(this->resampled(picture, picture.width * factor, picture.height * factor));
}

MapPreviewPicture MapPreviewUpscaler::resampled(const MapPreviewPicture& picture, int width, int height) const {
    // Separable: the rows first, then the columns.
    const auto channel = [](const MapPreviewPicture& source, int column, int row, int component) {
        column = std::clamp(column, 0, source.width - 1);
        row = std::clamp(row, 0, source.height - 1);
        return static_cast<float>(
            source.rgba.at((static_cast<std::size_t>(row) * static_cast<std::size_t>(source.width) +
                            static_cast<std::size_t>(column)) *
                               4 +
                           static_cast<std::size_t>(component)));
    };
    const auto store = [](MapPreviewPicture& target, int column, int row, int component, float value) {
        target.rgba.at((static_cast<std::size_t>(row) * static_cast<std::size_t>(target.width) +
                        static_cast<std::size_t>(column)) *
                           4 +
                       static_cast<std::size_t>(component)) =
            static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0f, 255.0f)));
    };
    MapPreviewPicture wide;
    wide.width = width;
    wide.height = picture.height;
    wide.rgba.assign(static_cast<std::size_t>(wide.width) * static_cast<std::size_t>(wide.height) * 4, 255);
    const float scaleX = static_cast<float>(picture.width) / static_cast<float>(width);
    for (int column = 0; column < width; ++column) {
        const float sourceX = (static_cast<float>(column) + 0.5f) * scaleX - 0.5f;
        const int first = static_cast<int>(std::floor(sourceX));
        const std::array<float, 4> weights = cubicWeights(sourceX - static_cast<float>(first));
        for (int row = 0; row < picture.height; ++row) {
            for (int component = 0; component < 4; ++component) {
                float value = 0.0f;
                for (int tap = 0; tap < 4; ++tap) {
                    value +=
                        weights.at(static_cast<std::size_t>(tap)) * channel(picture, first - 1 + tap, row, component);
                }
                store(wide, column, row, component, value);
            }
        }
    }
    MapPreviewPicture result;
    result.width = width;
    result.height = height;
    result.rgba.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4, 255);
    const float scaleY = static_cast<float>(picture.height) / static_cast<float>(height);
    for (int row = 0; row < height; ++row) {
        const float sourceY = (static_cast<float>(row) + 0.5f) * scaleY - 0.5f;
        const int first = static_cast<int>(std::floor(sourceY));
        const std::array<float, 4> weights = cubicWeights(sourceY - static_cast<float>(first));
        for (int column = 0; column < width; ++column) {
            for (int component = 0; component < 4; ++component) {
                float value = 0.0f;
                for (int tap = 0; tap < 4; ++tap) {
                    value +=
                        weights.at(static_cast<std::size_t>(tap)) * channel(wide, column, first - 1 + tap, component);
                }
                store(result, column, row, component, value);
            }
        }
    }
    return result;
}

MapPreviewPicture MapPreviewUpscaler::sharpened(const MapPreviewPicture& picture) const {
    // Unsharp mask: the picture plus 0.8 of its difference to a blur over 5 x 5 pixels (binomial 1 4 6 4 1).
    constexpr std::array<float, 5> kernel = {1.0f / 16, 4.0f / 16, 6.0f / 16, 4.0f / 16, 1.0f / 16};
    constexpr float amount = 0.8f;
    const auto at =
        [](const std::vector<float>& values, const MapPreviewPicture& shape, int column, int row, int component) {
            column = std::clamp(column, 0, shape.width - 1);
            row = std::clamp(row, 0, shape.height - 1);
            return values.at((static_cast<std::size_t>(row) * static_cast<std::size_t>(shape.width) +
                              static_cast<std::size_t>(column)) *
                                 4 +
                             static_cast<std::size_t>(component));
        };
    const std::vector<float> original(picture.rgba.begin(), picture.rgba.end());
    std::vector<float> horizontal(original.size(), 0.0f);
    for (int row = 0; row < picture.height; ++row) {
        for (int column = 0; column < picture.width; ++column) {
            for (int component = 0; component < 3; ++component) {
                float value = 0.0f;
                for (int tap = 0; tap < 5; ++tap) {
                    value += kernel.at(static_cast<std::size_t>(tap)) *
                             at(original, picture, column + tap - 2, row, component);
                }
                horizontal.at((static_cast<std::size_t>(row) * static_cast<std::size_t>(picture.width) +
                               static_cast<std::size_t>(column)) *
                                  4 +
                              static_cast<std::size_t>(component)) = value;
            }
        }
    }
    MapPreviewPicture result = picture;
    for (int row = 0; row < picture.height; ++row) {
        for (int column = 0; column < picture.width; ++column) {
            for (int component = 0; component < 3; ++component) {
                float blurred = 0.0f;
                for (int tap = 0; tap < 5; ++tap) {
                    blurred += kernel.at(static_cast<std::size_t>(tap)) *
                               at(horizontal, picture, column, row + tap - 2, component);
                }
                const std::size_t index = (static_cast<std::size_t>(row) * static_cast<std::size_t>(picture.width) +
                                           static_cast<std::size_t>(column)) *
                                              4 +
                                          static_cast<std::size_t>(component);
                const float sharp = original.at(index) + amount * (original.at(index) - blurred);
                result.rgba.at(index) = static_cast<std::uint8_t>(std::lround(std::clamp(sharp, 0.0f, 255.0f)));
            }
        }
    }
    return result;
}
