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

#include "Common/MapIdentityRecord.h"

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The text of the file MapIdentityStore keeps: a first line with the build the identities were computed by, then
// for each map a "map" line (path, CRC, size, how many files) and a "file" line per file (path, whether it is there,
// size, time), the fields split by tabs. Another build's text, or a text that does not read, gives no records: the
// identities are computed again rather than trusted. A path with a tab or a line break in it is not written.
class MapIdentityText {
  public:
    using Records = std::map<std::string, MapIdentityRecord, std::less<>>;

    std::string write(std::string_view build, const Records& records) const;

    Records read(std::string_view build, std::string_view text) const;

  private:
    std::string headerLine(std::string_view build) const;

    bool isWritable(std::string_view path) const;

    std::vector<std::string_view> linesOf(std::string_view text) const;

    std::vector<std::string_view> fieldsOf(std::string_view line) const;

    template<typename Number>
    std::optional<Number> numberOf(std::string_view text) const;
};
