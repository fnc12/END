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

#include "TrueTypeVdmxTable.h"

#include "SfntTableReader.h"

namespace {
    constexpr std::size_t headerBytes = 6;
    constexpr std::size_t ratioBytes = 4;
    constexpr std::size_t groupHeaderBytes = 4;
    constexpr std::size_t entryBytes = 6;
    constexpr std::uint8_t windowsAnsiCharacterSet = 1;
}

TrueTypeVdmxTable::TrueTypeVdmxTable(std::span<const std::uint8_t> tableBytes) : tableBytes(tableBytes) {}

std::optional<std::size_t> TrueTypeVdmxTable::findSquarePixelGroupOffset() const {
    const SfntTableReader reader(this->tableBytes);
    const std::optional<std::uint16_t> ratioCount = reader.uint16At(4);
    if (!ratioCount) {
        return std::nullopt;
    }
    const std::size_t groupOffsetsStart = headerBytes + *ratioCount * ratioBytes;
    for (std::size_t index = 0; index < *ratioCount; ++index) {
        const std::size_t offset = headerBytes + index * ratioBytes;
        const std::optional<std::uint8_t> characterSet = reader.uint8At(offset);
        const std::optional<std::uint8_t> xRatio = reader.uint8At(offset + 1);
        const std::optional<std::uint8_t> yStartRatio = reader.uint8At(offset + 2);
        const std::optional<std::uint8_t> yEndRatio = reader.uint8At(offset + 3);
        if (!characterSet || !xRatio || !yStartRatio || !yEndRatio) {
            return std::nullopt;
        }
        if (*characterSet != windowsAnsiCharacterSet) {
            continue;
        }
        const bool anyRatio = *xRatio == 0 && *yStartRatio == 0 && *yEndRatio == 0;
        const bool squareRatio = *xRatio != 0 && *yStartRatio <= *xRatio && *xRatio <= *yEndRatio;
        if (anyRatio || squareRatio) {
            const std::optional<std::uint16_t> groupOffset = reader.uint16At(groupOffsetsStart + index * 2);
            if (!groupOffset) {
                return std::nullopt;
            }
            return *groupOffset;
        }
    }
    return std::nullopt;
}

std::optional<TrueTypeVdmxTable::VerticalExtent> TrueTypeVdmxTable::extentFor(int pixelsPerEm) const {
    const std::optional<std::size_t> groupOffset = this->findSquarePixelGroupOffset();
    if (!groupOffset) {
        return std::nullopt;
    }
    const SfntTableReader reader(this->tableBytes);
    const std::optional<std::uint16_t> entryCount = reader.uint16At(*groupOffset);
    if (!entryCount) {
        return std::nullopt;
    }
    for (std::size_t index = 0; index < *entryCount; ++index) {
        const std::size_t offset = *groupOffset + groupHeaderBytes + index * entryBytes;
        const std::optional<std::uint16_t> height = reader.uint16At(offset);
        const std::optional<std::int16_t> maximumY = reader.int16At(offset + 2);
        const std::optional<std::int16_t> minimumY = reader.int16At(offset + 4);
        if (!height || !maximumY || !minimumY) {
            return std::nullopt;
        }
        if (*height == pixelsPerEm) {
            return VerticalExtent{*maximumY, -*minimumY};
        }
        if (*height > pixelsPerEm) {
            return std::nullopt;
        }
    }
    return std::nullopt;
}
