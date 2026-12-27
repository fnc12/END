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

#include "TrueTypeGaspTable.h"

#include "SfntTableReader.h"

namespace {
    // GASP_DOGRAY in the OpenType specification: antialias the glyphs of this size range.
    constexpr std::uint16_t grayscaleBehavior = 0x0002;
    constexpr std::size_t headerBytes = 4;
    constexpr std::size_t rangeBytes = 4;
}

TrueTypeGaspTable::TrueTypeGaspTable(std::span<const std::uint8_t> tableBytes) {
    const SfntTableReader reader(tableBytes);
    const std::optional<std::uint16_t> rangeCount = reader.uint16At(2);
    if (!rangeCount) {
        return;
    }
    for (std::size_t index = 0; index < *rangeCount; ++index) {
        const std::size_t offset = headerBytes + index * rangeBytes;
        const std::optional<std::uint16_t> maximumPixelsPerEm = reader.uint16At(offset);
        const std::optional<std::uint16_t> behavior = reader.uint16At(offset + 2);
        if (!maximumPixelsPerEm || !behavior) {
            return;
        }
        this->ranges.push_back(Range{*maximumPixelsPerEm, *behavior});
    }
}

bool TrueTypeGaspTable::isAntialiased(int pixelsPerEm) const {
    for (const Range& range: this->ranges) {
        if (pixelsPerEm <= range.maximumPixelsPerEm) {
            return (range.behavior & grayscaleBehavior) != 0;
        }
    }
    return true;
}
