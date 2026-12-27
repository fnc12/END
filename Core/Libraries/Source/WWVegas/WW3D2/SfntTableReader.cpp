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

#include "SfntTableReader.h"

SfntTableReader::SfntTableReader(std::span<const std::uint8_t> tableBytes) : tableBytes(tableBytes) {}

std::optional<std::uint8_t> SfntTableReader::uint8At(std::size_t offset) const {
    if (offset >= this->tableBytes.size()) {
        return std::nullopt;
    }
    return this->tableBytes[offset];
}

std::optional<std::uint16_t> SfntTableReader::uint16At(std::size_t offset) const {
    if (offset + 1 >= this->tableBytes.size()) {
        return std::nullopt;
    }
    return static_cast<std::uint16_t>((this->tableBytes[offset] << 8) | this->tableBytes[offset + 1]);
}

std::optional<std::int16_t> SfntTableReader::int16At(std::size_t offset) const {
    const std::optional<std::uint16_t> value = this->uint16At(offset);
    if (!value) {
        return std::nullopt;
    }
    return static_cast<std::int16_t>(*value);
}
