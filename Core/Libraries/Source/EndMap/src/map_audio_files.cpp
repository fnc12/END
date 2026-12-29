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

#include "end_map/map_audio_files.h"

#include "end_map/format_version_rule.h"

#include <algorithm>

namespace end_map {

    void MapAudioFiles::addTo(MapContent& mapContent, const std::map<std::string, std::string>& audioFiles) const {
        for (const auto& [name, bytes]: audioFiles) {
            std::erase_if(mapContent.mapFiles, [&name](const MapFileRow& mapFileRow) {
                return mapFileRow.name == name;
            });
            mapContent.mapFiles.push_back(MapFileRow{name, std::vector<char>(bytes.begin(), bytes.end())});
        }
        std::sort(mapContent.mapFiles.begin(),
                  mapContent.mapFiles.end(),
                  [](const MapFileRow& left, const MapFileRow& right) {
                      return left.name < right.name;
                  });
        const FormatVersionRule formatVersionRule;
        formatVersionRule.applyTo(mapContent);
    }
}
