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

// END @feature fnc12 15/12/2026 -listMaps (Common/MapListReport.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/MapListReport.h"

#include "Common/GlobalData.h"
#include "Common/LocalFileSystem.h"
#include "GameClient/MapCatalog.h"
#include "GameClient/MapListTabs.h"
#include "GameClient/MapUtil.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string_view>

Bool MapListReport::requested = FALSE;

namespace {
    AsciiString utf8(const UnicodeString& text) {
        AsciiString result;
        result.translate(text);
        return result;
    }

    const char* yesOrNo(Bool value) {
        return value ? "yes" : "no";
    }
}

Bool MapListReport::isRequested() {
    return requested;
}

void MapListReport::request() {
    requested = TRUE;
}

void MapListReport::searchIdentity(MapCache& mapCache) const {
    // No map's identity: a map whose identity could not be computed has 0 and 0.
    const UnsignedInt crc = 0xFFFFFFFF;
    const UnsignedInt size = 0xFFFFFFFF;
    for (int pass = 1; pass <= 2; ++pass) {
        const MapCache::EndIdentityCounts before = mapCache.getEndIdentityCounts();
        const auto started = std::chrono::steady_clock::now();
        mapCache.updateCache();
        const MapMetaData* found = mapCache.findMapByIdentity(crc, size);
        const auto milliseconds =
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
        const MapCache::EndIdentityCounts& after = mapCache.getEndIdentityCounts();
        printf("LIST_MAPS identity_search pass=%d computed=%d stored=%d found=%s ms=%lld\n",
               pass,
               int(after.computed - before.computed),
               int(after.stored - before.stored),
               yesOrNo(found != nullptr),
               (long long)milliseconds);
    }
}

Int MapListReport::run() const {
    const auto started = std::chrono::steady_clock::now();

    const char* userDataOverride = getenv("GENERALSX_USER_DATA_DIR");
    const Bool isOverridden = userDataOverride != nullptr && *userDataOverride != '\0';
    const AsciiString userDataDirectory = TheGlobalData->getPath_UserData();
    printf("LIST_MAPS user_data_dir='%s' source=%s\n",
           userDataDirectory.str(),
           isOverridden ? "GENERALSX_USER_DATA_DIR or -userDataDir"
                        : "the platform's default (no GENERALSX_USER_DATA_DIR, no -userDataDir)");

    // The MapCache.ini parser and the map name code find the cache as TheMapCache; the engine made none.
    auto mapCache = std::make_unique<MapCache>();
    mapCache->setWritesCacheFiles(FALSE);
    TheMapCache = mapCache.get();
    mapCache->updateCache();

    const AsciiString userMapDirectory = mapCache->getUserMapDir();
    AsciiString userMapCache = userMapDirectory;
    userMapCache.concat(getNativePathSeparator());
    userMapCache.concat("MapCache.ini");
    printf("LIST_MAPS user_maps_dir='%s' exists=%s map_cache_ini_exists=%s\n",
           userMapDirectory.str(),
           yesOrNo(TheLocalFileSystem->doesFileExist(userMapDirectory.str())),
           yesOrNo(TheLocalFileSystem->doesFileExist(userMapCache.str())));
    printf("LIST_MAPS game_maps_dir='%s' (the game's archives and folder)\n", mapCache->getMapDir().str());

    const auto mapCatalog = std::make_unique<MapCatalog>(*mapCache);
    const MapListTabs mapListTabs;
    AsciiString summary;
    size_t rejectedCount = 0;
    for (const MapListTab tab: mapListTabs.order()) {
        const std::string_view tabName = mapListTabs.nameOf(tab);
        const std::vector<MapCatalogEntry> entries = mapCatalog->skirmishList(tab);
        const std::vector<MapCatalogRejection> rejections = mapCatalog->skirmishRejections(tab);
        printf("LIST_MAPS tab=%.*s maps=%d rejected=%d\n",
               int(tabName.size()),
               tabName.data(),
               int(entries.size()),
               int(rejections.size()));
        for (const MapCatalogEntry& entry: entries) {
            printf("LIST_MAPS map tab=%.*s players=%d name='%s' file='%s'\n",
                   int(tabName.size()),
                   tabName.data(),
                   entry.metaData->m_numPlayers,
                   utf8(entry.metaData->m_displayName).str(),
                   entry.fileName.str());
            // END @feature fnc12 17/12/2026 A map of a newer END: listed, not playable (GameClient/MapUtil.h).
            if (entry.metaData->needsNewerEnd) {
                printf("LIST_MAPS needs_newer_end tab=%.*s file='%s'\n",
                       int(tabName.size()),
                       tabName.data(),
                       entry.fileName.str());
            }
        }
        for (const MapCatalogRejection& rejection: rejections) {
            printf("LIST_MAPS rejected tab=%.*s file='%s' reason='%s'\n",
                   int(tabName.size()),
                   tabName.data(),
                   rejection.fileName.str(),
                   rejection.reason.str());
        }
        AsciiString count;
        count.format(" %.*s=%d", int(tabName.size()), tabName.data(), int(entries.size()));
        summary.concat(count);
        rejectedCount += rejections.size();
    }

    if (TheGlobalData->m_commandLineData.listMapsIdentitySearch) {
        this->searchIdentity(*mapCache);
    }

    TheMapCache = nullptr;
    const auto milliseconds =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
    printf("LIST_MAPS ok%s rejected=%d lists_ms=%lld\n", summary.str(), int(rejectedCount), (long long)milliseconds);
    fflush(stdout);
    return 0;
}
