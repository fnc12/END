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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/EndMapReport.h"

#include "Common/EndMap.h"
#include "GameClient/MapUtil.h"

#include "end_map/content_digester.h"

#include <format>
#include <iostream>

void EndMapReport::print() const {
    if (!TheEndMap->isOpen()) {
        std::cerr << "TEST_MAP end_map open=no\n";
        return;
    }
    const end_map::MapContent& mapContent = TheEndMap->content();
    AsciiString iniRows;
    for (const end_map::MapIniRow& mapIniRow: mapContent.mapIni) {
        if (iniRows.isNotEmpty()) {
            iniRows.concat(',');
        }
        iniRows.concat(mapIniRow.name.c_str());
    }
    AsciiString files;
    for (const end_map::MapFileRow& mapFileRow: mapContent.mapFiles) {
        if (files.isNotEmpty()) {
            files.concat(',');
        }
        files.concat(mapFileRow.name.c_str());
    }
    const end_map::ContentDigester contentDigester;
    const end_map::ContentDigest contentDigest = contentDigester.digest(mapContent);
    const MapMetaData* mapMetaData = TheMapCache ? TheMapCache->findMap(TheEndMap->mapPath().c_str()) : nullptr;
    std::cerr << std::format("TEST_MAP end_map open=yes file={} converter_version={:d} chunks={:d} ini={} strings={:d} "
                             "files={} crc={:08X} size={:d}"
                             " cache_crc={:08X} cache_size={:d} legacy_crc={:08X} legacy_size={:d}\n",
                             TheEndMap->isFromEndMapFile() ? "end_map" : "ea_map",
                             int(mapContent.mapInfo.converterVersion),
                             int(mapContent.mapChunks.bytes.size()),
                             iniRows.isEmpty() ? "-" : iniRows.str(),
                             int(mapContent.mapStrings.size()),
                             files.isEmpty() ? "-" : files.str(),
                             contentDigest.crc,
                             UnsignedInt(contentDigest.size),
                             mapMetaData ? mapMetaData->m_CRC : 0,
                             mapMetaData ? mapMetaData->m_filesize : 0,
                             mapMetaData ? mapMetaData->legacyCRC : 0,
                             mapMetaData ? mapMetaData->legacySize : 0);
}
