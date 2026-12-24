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

#include <cstdio>

void EndMapReport::print() const {
    if (!TheEndMap->isOpen()) {
        fprintf(stderr, "TEST_MAP end_map open=no\n");
        fflush(stderr);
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
    const MapMetaData* md = TheMapCache ? TheMapCache->findMap(TheEndMap->mapPath().c_str()) : nullptr;
    fprintf(
        stderr,
        "TEST_MAP end_map open=yes file=%s converter_version=%d chunks=%d ini=%s strings=%d files=%s crc=%08X size=%u"
        " cache_crc=%08X cache_size=%u legacy_crc=%08X legacy_size=%u\n",
        TheEndMap->isFromEndMapFile() ? "end_map" : "ea_map",
        int(mapContent.mapInfo.converterVersion),
        int(mapContent.mapChunks.bytes.size()),
        iniRows.isEmpty() ? "-" : iniRows.str(),
        int(mapContent.mapStrings.size()),
        files.isEmpty() ? "-" : files.str(),
        contentDigest.crc,
        UnsignedInt(contentDigest.size),
        md ? md->m_CRC : 0,
        md ? md->m_filesize : 0,
        md ? md->legacyCRC : 0,
        md ? md->legacySize : 0);
    fflush(stderr);
}
