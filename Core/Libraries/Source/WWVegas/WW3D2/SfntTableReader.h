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

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

// Reads the big-endian fields of a TrueType (sfnt) table. Every read is bounds checked: a field that does not fit
// in the table is absent, so a truncated or malformed table can never be read past its end.
class SfntTableReader {
  public:
    explicit SfntTableReader(std::span<const std::uint8_t> tableBytes);

    std::optional<std::uint8_t> uint8At(std::size_t offset) const;
    std::optional<std::uint16_t> uint16At(std::size_t offset) const;
    std::optional<std::int16_t> int16At(std::size_t offset) const;

  private:
    std::span<const std::uint8_t> tableBytes;
};
