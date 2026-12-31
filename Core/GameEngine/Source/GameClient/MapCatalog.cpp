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

// The map lists of the map dialogs (GameClient/MapCatalog.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameClient/MapCatalog.h"

#include "Common/STLTypedefs.h"
#include "GameClient/EditorTestMapPath.h"
#include "GameClient/MapListTabs.h"
#include "GameClient/MapUtil.h"
#include "GameNetwork/NetworkDefs.h"

#include <map>
#include <string_view>

namespace {
    AsciiString utf8(const UnicodeString& text) {
        AsciiString result;
        result.translate(text);
        return result;
    }
}

MapCatalog::MapCatalog(const MapCache& mapCache) : mapCache(mapCache) {}

AsciiString MapCatalog::directory(Bool useSystemMaps) const {
    AsciiString folder = useSystemMaps ? mapCache.getMapDir() : mapCache.getUserMapDir();
    folder.toLower();
    return folder;
}

void MapCatalog::collect(std::optional<MapListTab> tab,
                         Bool useSystemMaps,
                         Bool isMultiplayer,
                         std::vector<MapCatalogEntry>* entries,
                         std::vector<MapCatalogRejection>* rejections) const {
    const MapListTabs mapListTabs;
    const EditorTestMapPath editorTestMapPath;
    const AsciiString folder = directory(useSystemMaps);
    const auto isInList = [&](const AsciiString& fileName, const MapMetaData& metaData) {
        const Bool inTab = !tab || mapListTabs.tabOf(metaData.m_isOfficial, MapCache::isEndMapPath(fileName)) == *tab;
        return inTab && fileName.startsWithNoCase(folder.str()) && metaData.m_isMultiplayer == isMultiplayer;
    };
    // The END Editor's Play test copy holds the edited map under that map's name (an official map's too): it is the
    // game the editor starts, not one of the player's maps, so no list shows it.
    const auto isEditorTestCopy = [&editorTestMapPath](const AsciiString& fileName) {
        return editorTestMapPath.isTestCopy(std::string_view(fileName.str(), fileName.getLength()));
    };
    const auto reject = [rejections](const AsciiString& fileName, const AsciiString& reason) {
        if (rejections != nullptr) {
            rejections->push_back(MapCatalogRejection{fileName, reason});
        }
    };

    for (const auto& [fileName, metaData]: mapCache) {
        if (isInList(fileName, metaData) && isEditorTestCopy(fileName)) {
            reject(fileName, "the END Editor's Play test copy, not one of the maps");
            continue;
        }
        if (isInList(fileName, metaData) && (metaData.m_numPlayers < 1 || metaData.m_numPlayers > MAX_SLOTS)) {
            AsciiString reason;
            reason.format("%d start positions: a map list shows maps with 1 to %d", metaData.m_numPlayers, MAX_SLOTS);
            reject(fileName, reason);
        }
    }

    using MapsByName = std::map<UnicodeString, const MapCache::value_type*, rts::less_than_nocase<UnicodeString>>;
    for (Int numberOfPlayers = 1; numberOfPlayers <= MAX_SLOTS; ++numberOfPlayers) {
        MapsByName mapsByName;
        for (const MapCache::value_type& item: mapCache) {
            const AsciiString& fileName = item.first;
            const MapMetaData& metaData = item.second;
            if (metaData.m_numPlayers != numberOfPlayers || !isInList(fileName, metaData) ||
                isEditorTestCopy(fileName)) {
                continue;
            }
            if (metaData.m_displayName.isEmpty()) {
                reject(fileName, "no display name");
                continue;
            }
#if RTS_ZEROHOUR
            // Patch 1.03 -- Purposely filter out these broken maps that exist in Generals.
            if (!fileName.compare("maps\\armored fury\\armored fury.map") ||
                !fileName.compare("maps\\scorched earth\\scorched earth.map")) {
                reject(fileName, "left out of the lists since Zero Hour's patch 1.03 (broken in Generals)");
                continue;
            }
#endif
            const auto [found, inserted] = mapsByName.try_emplace(metaData.m_displayName, &item);
            if (!inserted) {
                AsciiString reason;
                reason.format("its name '%s' is also the name of %s, which the list shows instead",
                              utf8(metaData.m_displayName).str(),
                              fileName.str());
                reject(found->second->first, reason);
                found->second = &item;
            }
        }
        if (entries != nullptr) {
            for (const auto& [displayName, item]: mapsByName) {
                entries->push_back(MapCatalogEntry{item->first, &item->second});
            }
        }
    }

    // The maps of a newer END after the others, by name: shown, not playable
    // (MapMetaData::needsNewerEnd). Their players are unknown, so only the multiplayer lists show them.
    if (entries != nullptr && isMultiplayer) {
        using NewerMapsByName = std::map<UnicodeString, const MapCatalogEntry, rts::less_than_nocase<UnicodeString>>;
        NewerMapsByName newerMapsByName;
        for (const auto& [fileName, metaData]: mapCache.newerEndMaps()) {
            const Bool inTab =
                !tab || mapListTabs.tabOf(metaData.m_isOfficial, MapCache::isEndMapPath(fileName)) == *tab;
            if (inTab && fileName.startsWithNoCase(folder.str()) && !isEditorTestCopy(fileName)) {
                newerMapsByName.try_emplace(metaData.m_displayName, MapCatalogEntry{fileName, &metaData});
            }
        }
        for (const auto& [displayName, entry]: newerMapsByName) {
            entries->push_back(entry);
        }
    }
}

std::vector<MapCatalogEntry>
MapCatalog::list(std::optional<MapListTab> tab, Bool useSystemMaps, Bool isMultiplayer) const {
    std::vector<MapCatalogEntry> entries;
    collect(tab, useSystemMaps, isMultiplayer, &entries, nullptr);
    return entries;
}

std::vector<MapCatalogRejection>
MapCatalog::rejections(std::optional<MapListTab> tab, Bool useSystemMaps, Bool isMultiplayer) const {
    std::vector<MapCatalogRejection> rejections;
    const MapListTabs mapListTabs;
    const AsciiString folder = directory(useSystemMaps);
    for (const MapCatalogRejection& rejection: mapCache.rejectedFiles()) {
        const Bool inTab = !tab || mapListTabs.tabOf(useSystemMaps, MapCache::isEndMapPath(rejection.fileName)) == *tab;
        if (inTab && rejection.fileName.startsWithNoCase(folder.str())) {
            rejections.push_back(rejection);
        }
    }
    collect(tab, useSystemMaps, isMultiplayer, nullptr, &rejections);
    return rejections;
}

std::vector<MapCatalogEntry> MapCatalog::skirmishList(MapListTab tab) const {
    const Bool useSystemMaps = tab != MapListTab::UnofficialMaps;
    std::vector<MapCatalogEntry> entries;
    if (tab == MapListTab::UnofficialMaps) {
        collect(tab, useSystemMaps, FALSE, &entries, nullptr);
    }
    collect(tab, useSystemMaps, TRUE, &entries, nullptr);
    return entries;
}

std::vector<MapCatalogRejection> MapCatalog::skirmishRejections(MapListTab tab) const {
    const Bool useSystemMaps = tab != MapListTab::UnofficialMaps;
    std::vector<MapCatalogRejection> rejections = this->rejections(tab, useSystemMaps, TRUE);
    if (tab == MapListTab::UnofficialMaps) {
        collect(tab, useSystemMaps, FALSE, nullptr, &rejections);
    }
    return rejections;
}
