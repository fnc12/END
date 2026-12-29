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

// Puts a map's own audio files into its content: map_files in name order (its primary key's) and
// map_info.format_version the one the content then needs (FormatVersionRule).

#include "map_content.h"

#include <map>
#include <string>

namespace end_map {

    class MapAudioFiles {
      public:
        // Each file name to its bytes (MapAudioFileName); a name already in map_files is replaced.
        void addTo(MapContent& mapContent, const std::map<std::string, std::string>& audioFiles) const;
    };
}
