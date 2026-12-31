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

#include "Common/MapFileStamps.h"

#include <map>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// MapFileStamps for the tests: records every call in `calls` (the arguments copied) and answers the stamp of
// `stamps` for the path, else that the file is not there. Nothing is read from the disk.
class MapFileStampsMock final : public MapFileStamps {
  public:
    struct StampCall {
        std::string path;

        bool operator==(const StampCall&) const = default;
    };

    using Call = std::variant<StampCall>;

    // The calls in the order they were made; stamp is const (as the interface's), the record is not.
    mutable std::vector<Call> calls;

    // What stamp answers, by path.
    std::map<std::string, MapFileStamp, std::less<>> stamps;

    MapFileStamp stamp(std::string_view path) const override;
};
