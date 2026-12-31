/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// FILE: MapUtil.cpp //////////////////////////////////////////////////////////////////////////////
// Author: Matt Campbell, December 2001
// Description: Map utility/convenience routines
///////////////////////////////////////////////////////////////////////////////////////////////////

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/crc.h"
#include "Common/FileSystem.h"
#include "Common/LocalFileSystem.h"
#include "Common/file.h"
#include "Common/GlobalData.h"
#include "Common/GameState.h"
#include "Common/GameEngine.h"
#include "Common/NameKeyGenerator.h"
#include "Common/DataChunk.h"
#include "Common/MapReaderWriterInfo.h"
#include "Common/MessageStream.h"
#include "Common/WellKnownKeys.h"
#include "Common/INI.h"
#include "Common/QuotedPrintable.h"
#include "Common/SkirmishBattleHonors.h"
#include "Common/ThingFactory.h"
#include "Common/ThingTemplate.h"
#include "Common/MapObject.h"
#include "GameClient/GameText.h"
#include "GameClient/WindowLayout.h"
#include "GameClient/Gadget.h"
#include "GameClient/Image.h"
#include "GameClient/Shell.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/MapUtil.h"
#include "GameClient/MapCatalog.h"
#include "GameClient/MapListTabs.h"
#include "GameClient/MapPreviewUpscaler.h"
#include "GameLogic/GameLogic.h"
#include "Common/EndMapSource.h"
#include "end_map/content_digester.h"
#include "end_map/format.h"
#include "GameClient/EndMenuText.h"
#include "end_map/format_version_probe.h"
#include "end_map/map_file_names.h"
#include "end_map/map_string_labels.h"
#include "end_map/slot_rules_cache_text.h"
#include "Common/MapIdentityStore.h"
#include "gitinfo.h"
#include "PlatformCacheDirectory.h"
#include "end_map/ea_map_converter.h"
#include <filesystem>
#include <format>
#include <string_view>
#include <variant>
#include "GameLogic/FPUControl.h"
#include "GameNetwork/GameInfo.h"
#include "GameNetwork/NetworkDefs.h"

//-------------------------------------------------------------------------------
// PRIVATE DATA ///////////////////////////////////////////////////////////////////////////////////

static Int m_width = 0;  ///< Height map width.
static Int m_height = 0;  ///< Height map height (y size of array).
static Int m_borderSize = 0;  ///< Non-playable border area.
static std::vector<ICoord2D> m_boundaries;  ///< All the boundaries we use for the map
static Int m_dataSize = 0;  ///< size of m_data.
static UnsignedByte* m_data = nullptr;  ///< array of z(height) values in the height map.
static Dict worldDict = 0;

static WaypointMap* m_waypoints = nullptr;
static Coord3DList m_supplyPositions;
static Coord3DList m_techPositions;

static Int m_mapDX = 0;
static Int m_mapDY = 0;

static UnsignedInt calcCRC(const AsciiString& fileName) {
    CRC theCRC;
    theCRC.clear();

    File* fp = TheFileSystem->openFile(fileName.str(), File::READ);
    if (!fp) {
        DEBUG_CRASH(("Couldn't open '%s'", fileName.str()));
        return 0;
    }

    UnsignedByte buffer[4096];
    Int bytesRead;
    while ((bytesRead = fp->read(buffer, 4096)) > 0) {
        theCRC.computeCRC(buffer, bytesRead);
    }

    fp->close();
    fp = nullptr;

    return theCRC.get();
}

static Bool ParseObjectDataChunk(DataChunkInput& file, DataChunkInfo* info, void* userData) {
    Bool readDict = info->version >= K_OBJECTS_VERSION_2;

    Coord3D loc;
    loc.x = file.readReal();
    loc.y = file.readReal();
    loc.z = file.readReal();
    if (info->version <= K_OBJECTS_VERSION_2) {
        loc.z = 0;
    }

    Real angle = file.readReal();
    Int flags = file.readInt();
    AsciiString name = file.readAsciiString();
    Dict d;
    if (readDict) {
        d = file.readDict();
    }
    MapObject* pThisOne;

    // create the map object
    // Without the object templates (-listMaps loads none: Common/MapListReport.h)
    // the waypoints are still read; the tech and supply positions (only the preview draws them) are not.
    const ThingTemplate* thingTemplate =
        TheThingFactory != nullptr ? TheThingFactory->findTemplate(name, FALSE) : nullptr;
    pThisOne = newInstance(MapObject)(loc, name, angle, flags, &d, thingTemplate);

    //DEBUG_LOG(("obj %s owner %s",name.str(),d.getAsciiString(TheKey_originalOwner).str()));

    if (pThisOne->getProperties()->getType(TheKey_waypointID) == Dict::DICT_INT) {
        pThisOne->setIsWaypoint();

        // grab useful info
        (*m_waypoints)[pThisOne->getWaypointName()] = loc;
    } else if (pThisOne->getThingTemplate() && pThisOne->getThingTemplate()->isKindOf(KINDOF_TECH_BUILDING)) {
        m_techPositions.push_back(loc);
    } else if (pThisOne->getThingTemplate() &&
               pThisOne->getThingTemplate()->isKindOf(KINDOF_SUPPLY_SOURCE_ON_PREVIEW)) {
        m_supplyPositions.push_back(loc);
    }

    deleteInstance(pThisOne);
    return TRUE;
}

static Bool ParseObjectsDataChunk(DataChunkInput& file, DataChunkInfo* info, void* userData) {
    file.m_currentObject = nullptr;
    file.registerParser("Object", info->label, ParseObjectDataChunk);
    return (file.parse(userData));
}

static Bool ParseWorldDictDataChunk(DataChunkInput& file, DataChunkInfo* info, void* userData) {
    worldDict = file.readDict();
    return true;
}

static Bool ParseSizeOnly(DataChunkInput& file, DataChunkInfo* info, void* userData) {
    m_width = file.readInt();
    m_height = file.readInt();
    if (info->version >= K_HEIGHT_MAP_VERSION_3) {
        m_borderSize = file.readInt();
    } else {
        m_borderSize = 0;
    }

    if (info->version >= K_HEIGHT_MAP_VERSION_4) {
        Int numBorders = file.readInt();
        m_boundaries.resize(numBorders);
        for (int i = 0; i < numBorders; ++i) {
            m_boundaries[i].x = file.readInt();
            m_boundaries[i].y = file.readInt();
        }
    }
    return true;

    m_dataSize = file.readInt();
    m_data = NEW UnsignedByte[m_dataSize];  // pool[]ify
    if (m_dataSize <= 0 || (m_dataSize != (m_width * m_height))) {
        throw ERROR_CORRUPT_FILE_FORMAT;
    }
    file.readArrayOfBytes((char*)m_data, m_dataSize);
    // Resize me.
    if (info->version == K_HEIGHT_MAP_VERSION_1) {
        Int newWidth = (m_width + 1) / 2;
        Int newHeight = (m_height + 1) / 2;
        Int i, j;
        for (i = 0; i < newHeight; i++) {
            for (j = 0; j < newWidth; j++) {
                m_data[i * newWidth + j] = m_data[2 * i * m_width + 2 * j];
            }
        }
        m_width = newWidth;
        m_height = newHeight;
    }
    return true;
}

static Bool ParseSizeOnlyInChunk(DataChunkInput& file, DataChunkInfo* info, void* userData) {
    return ParseSizeOnly(file, info, userData);
}

static Bool loadMap(const AsciiString& filename) {
    CachedFileInputStream fileStrm;

    if (!fileStrm.open(filename)) {
        return FALSE;
    }

    ChunkInputStream* pStrm = &fileStrm;

    DataChunkInput file(pStrm);

    m_waypoints = NEW WaypointMap;

    file.registerParser("HeightMapData", AsciiString::TheEmptyString, ParseSizeOnlyInChunk);
    file.registerParser("WorldInfo", AsciiString::TheEmptyString, ParseWorldDictDataChunk);
    file.registerParser("ObjectsList", AsciiString::TheEmptyString, ParseObjectsDataChunk);
    // A file that is not a map is refused, not thrown: nothing caught
    // the throw, so one such file in the user Maps folder stopped the game at start.
    if (!file.parse(nullptr)) {
        return FALSE;
    }

    m_mapDX = m_width - 2 * m_borderSize;
    m_mapDY = m_height - 2 * m_borderSize;

    return TRUE;
}

static void resetMap() {
    delete[] m_data;
    m_data = nullptr;

    delete m_waypoints;
    m_waypoints = nullptr;

    m_techPositions.clear();
    m_supplyPositions.clear();
}

static void getExtent(Region3D* extent) {
    extent->lo.x = 0.0f;

    extent->lo.y = 0.0f;

    // Note - m_mapDX & Y are the number of height map grids wide, so we have to
    // multiply by the grid width.
    extent->hi.x = m_mapDX * MAP_XY_FACTOR;
    extent->hi.y = m_mapDY * MAP_XY_FACTOR;

    extent->lo.z = 0;
    extent->hi.z = 0;
}

//-------------------------------------------------------------------------------

void WaypointMap::update() {
    if (!m_waypoints) {
        m_numStartSpots = 1;
        return;
    }

    this->clear();

    AsciiString startingCamName = TheNameKeyGenerator->keyToName(TheKey_InitialCameraPosition);
    WaypointMap::const_iterator it;

    it = m_waypoints->find(startingCamName);
    if (it != m_waypoints->end()) {
        (*this)[startingCamName] = it->second;
    }

    m_numStartSpots = 0;
    for (Int i = 0; i < MAX_SLOTS; ++i) {
        startingCamName.format("Player_%d_Start", i + 1);  // start pos waypoints are 1-based
        it = m_waypoints->find(startingCamName);
        if (it != m_waypoints->end()) {
            (*this)[startingCamName] = it->second;
            ++m_numStartSpots;
        } else {
            break;
        }
    }

    m_numStartSpots = max(1, m_numStartSpots);
}

const char* const MapCache::mapCacheName = "MapCache.ini";

AsciiString MapCache::getMapDir() const {
    return "Maps";
}

AsciiString MapCache::getUserMapDir() const {
    AsciiString tmp = TheGlobalData->getPath_UserData();
    tmp.concat(getMapDir());
    return tmp;
}

AsciiString MapCache::getMapExtension() const {
    return "map";
}

AsciiString MapCache::getCachePath(const AsciiString& mapDir) {
    AsciiString path = mapDir;
    FileSystem::ensureTrailingPathSeparatorInPath(path);
    path.concat(mapCacheName);
    return path;
}

void MapCache::writeCacheINI(const AsciiString& mapDir) {
    if (!writesCacheFiles) {
        return;
    }
    AsciiString filepath = getCachePath(mapDir);

    TheFileSystem->createDirectory(mapDir);

    FILE* fp = fopen(filepath.str(), "w");
    DEBUG_ASSERTCRASH(fp != nullptr, ("Failed to create %s", filepath.str()));
    if (fp == nullptr) {
        return;
    }

    fprintf(fp, "; FILE: %s /////////////////////////////////////////////////////////////\n", filepath.str());
    fprintf(fp, "; This INI file is auto-generated - do not modify\n");
    fprintf(fp, "; /////////////////////////////////////////////////////////////////////////////\n");

    MapCache::iterator it = begin();
    for (; it != end(); ++it) {
        if (it->first.startsWithNoCase(mapDir.str())) {
            const MapMetaData& md = it->second;
            fprintf(fp, "\nMapCache %s\n", AsciiStringToQuotedPrintable(it->first.str()).str());
            // The file's own size and CRC, as the format always had.
            fprintf(fp, "  fileSize = %u\n", md.legacySize);
            fprintf(fp, "  fileCRC = %u\n", md.legacyCRC);
            fprintf(fp, "  timestampLo = %d\n", md.m_timestamp.m_lowTimeStamp);
            fprintf(fp, "  timestampHi = %d\n", md.m_timestamp.m_highTimeStamp);
            fprintf(fp, "  isOfficial = %s\n", (md.m_isOfficial) ? "yes" : "no");

            fprintf(fp, "  isMultiplayer = %s\n", (md.m_isMultiplayer) ? "yes" : "no");
            fprintf(fp, "  numPlayers = %d\n", md.m_numPlayers);

            fprintf(fp,
                    "  extentMin = X:%2.2f Y:%2.2f Z:%2.2f\n",
                    md.m_extent.lo.x,
                    md.m_extent.lo.y,
                    md.m_extent.lo.z);
            fprintf(fp,
                    "  extentMax = X:%2.2f Y:%2.2f Z:%2.2f\n",
                    md.m_extent.hi.x,
                    md.m_extent.hi.y,
                    md.m_extent.hi.z);

// BAD AND NOW UNUSED:  the mapcache.ini should not contain localized data... using the lookup tag instead
#if RTS_GENERALS
            fprintf(fp, "  displayName = %s\n", UnicodeStringToQuotedPrintable(md.m_displayName).str());
#else
            fprintf(fp, "  nameLookupTag = %s\n", md.m_nameLookupTag.str());
#endif

            Coord3D pos;
            WaypointMap::const_iterator itw = md.m_waypoints.begin();
            for (; itw != md.m_waypoints.end(); ++itw) {
                pos = itw->second;
                fprintf(fp, "  %s = X:%2.2f Y:%2.2f Z:%2.2f\n", itw->first.str(), pos.x, pos.y, pos.z);
            }
            Coord3DList::const_iterator itc3d = md.m_techPositions.begin();
            for (; itc3d != md.m_techPositions.end(); ++itc3d) {
                pos = *itc3d;
                fprintf(fp, "  techPosition = X:%2.2f Y:%2.2f Z:%2.2f\n", pos.x, pos.y, pos.z);
            }

            itc3d = md.m_supplyPositions.begin();
            for (; itc3d != md.m_supplyPositions.end(); ++itc3d) {
                pos = *itc3d;
                fprintf(fp, "  supplyPosition = X:%2.2f Y:%2.2f Z:%2.2f\n", pos.x, pos.y, pos.z);
            }
            // An END map's slot rules and map rules; an EA map's entry stays as it always was.
            if (isEndMapPath(it->first)) {
                const end_map::SlotRulesCacheText slotRulesCacheText;
                fputs(slotRulesCacheText.lines(md.mapSlots, md.mapRules).c_str(), fp);
            }
            fprintf(fp, "END\n\n");
        }
    }

    fclose(fp);
}

MapCache::MapCache() :
    m_doCreateStandardMapCacheINI(TRUE), m_doLoadStandardMapCacheINI(TRUE), m_doLoadUserMapCacheINI(TRUE) {}

MapCache::~MapCache() {
    this->saveStoredIdentities();
}

void MapCache::updateCache() {
    setFPMode();

    this->saveStoredIdentities();

    // The END identities are checked again when asked for: a side
    // file (map.ini, map.str, ...) may have changed since (computeEndIdentity).
    for (MapCache::iterator it = begin(); it != end(); ++it) {
        it->second.endIdentity.checked = false;
    }

    const AsciiString mapDir = getMapDir();
    const AsciiString userMapDir = getUserMapDir();

    // Create the standard map cache if required. Is only relevant for Mod developers.
    // TheSuperHackers @tweak This step is done before loading any other map caches to not poison the cached state.
    if (m_doCreateStandardMapCacheINI) {
#if defined(RTS_DEBUG)
        // only create the map cache file if "Maps" folder exists
        const Bool buildMapCache = TheLocalFileSystem->doesFileExist(mapDir.str());
#else
        const Bool buildMapCache = TheGlobalData->m_buildMapCache;
#endif
        if (buildMapCache) {
            const Bool isOfficial = TRUE;
            const Bool filterByAllowedMaps = !m_allowedMaps.empty();

            if (loadMapsFromDisk(mapDir, isOfficial, filterByAllowedMaps)) {
                writeCacheINI(mapDir);
            }
        }
        m_doCreateStandardMapCacheINI = FALSE;
    }

    // Load user map cache first.
    if (m_doLoadUserMapCacheINI) {
        loadMapsFromMapCacheINI(userMapDir);
        m_doLoadUserMapCacheINI = FALSE;
    }

    // Load user maps from disk and update any discrepancies from the map cache.
    if (loadMapsFromDisk(userMapDir, FALSE)) {
        writeCacheINI(userMapDir);
        m_doLoadStandardMapCacheINI = TRUE;
    }

    // Load standard maps from map cache last.
    // This overwrites matching user maps to prevent munkees getting rowdy :)
    if (m_doLoadStandardMapCacheINI) {
        loadMapsFromMapCacheINI(mapDir);
        m_doLoadStandardMapCacheINI = FALSE;
    }

    // END's official maps, after EA's (MapUtil.h).
    loadEndMapsFromArchives(mapDir);
}

void MapCache::loadEndMapsFromArchives(const AsciiString& mapDir) {
    forgetRejectedFiles(mapDir);
    AsciiString toplevelPattern;
    toplevelPattern.format("%s%c", mapDir.str(), getNativePathSeparator());
    AsciiString filenamePattern;
    filenamePattern.format("*%s", end_map::Format::extension.data());
    FilenameList filepathList;
    TheFileSystem->getFileListInDirectory(toplevelPattern, filenamePattern, filepathList, TRUE);
    for (const AsciiString& filepath: filepathList) {
        AsciiString filepathLower = filepath;
        filepathLower.toLower();
        if (!isEndMapPath(filepathLower)) {
            continue;
        }
        FileInfo fileInfo;
        if (!TheFileSystem->getFileInfo(filepath, &fileInfo)) {
            continue;
        }
        addMap(mapDir, filepath, filepathLower, fileInfo, TRUE);
    }
}

void MapCache::forgetRejectedFiles(const AsciiString& mapDir) {
    std::erase_if(rejectedFileList, [&mapDir](const MapCatalogRejection& rejection) {
        return rejection.fileName.startsWithNoCase(mapDir.str());
    });
    // And its maps of a newer END: found again when it is read.
    std::erase_if(this->mapsOfNewerEnd, [&mapDir](const auto& item) {
        return item.first.startsWithNoCase(mapDir.str());
    });
}

const std::map<AsciiString, MapMetaData>& MapCache::newerEndMaps() const {
    return this->mapsOfNewerEnd;
}

const MapMetaData* MapCache::findMapOfNewerEnd(AsciiString mapName) const {
    mapName.toLower();
    const auto found = this->mapsOfNewerEnd.find(mapName);
    if (found == this->mapsOfNewerEnd.end()) {
        return nullptr;
    }
    return &found->second;
}

// A map file the game cannot read that is an END map of a newer END (its header's format
// version, end_map::FormatVersionProbe): kept as such, with its folder's name, instead of being left out unseen.
Bool MapCache::addMapOfNewerEnd(const AsciiString& fileName, const AsciiString& lowerFileName, Bool isOfficial) {
    const EndMapSource endMapSource;
    const std::optional<std::string> bytes = endMapSource.readFile(fileName.str());
    const end_map::FormatVersionProbe formatVersionProbe;
    if (!bytes.has_value() || !formatVersionProbe.isOfNewerEnd(*bytes)) {
        return FALSE;
    }
    MapMetaData mapMetaData;
    mapMetaData.m_fileName = lowerFileName;
    mapMetaData.m_isOfficial = isOfficial;
    mapMetaData.m_doesExist = TRUE;
    mapMetaData.m_isMultiplayer = TRUE;
    mapMetaData.m_numPlayers = 0;
    mapMetaData.needsNewerEnd = TRUE;
    // The folder's name: the map's own name is in what this build cannot read.
    std::string_view path(fileName.str());
    const std::size_t fileStart = path.find_last_of("\\/");
    if (fileStart != std::string_view::npos) {
        path = path.substr(0, fileStart);
    }
    const std::size_t folderStart = path.find_last_of("\\/");
    if (folderStart != std::string_view::npos) {
        path = path.substr(folderStart + 1);
    }
    mapMetaData.title.translate(AsciiString(std::string(path).c_str()));
    mapMetaData.m_displayName = mapMetaData.title;
    mapMetaData.m_displayName.concat(L" - ");
    // Which END it needs, when its file says it ("needs END 0.1.6 or newer"), in the
    // language of the label it replaces (GameText decides END's menu language).
    const UnicodeString needsNewerEnd = TheGameText->fetch("GUI:EndMapNeedsNewerEnd");
    const std::optional<std::string> minimumEndVersion = formatVersionProbe.minimumEndVersion(*bytes);
    if (minimumEndVersion.has_value()) {
        const EndMenuText endMenuText;
        const std::wstring version(minimumEndVersion->begin(), minimumEndVersion->end());
        const bool russian = endMenuText.isRussianText(needsNewerEnd.str());
        mapMetaData.m_displayName.concat(endMenuText.mapNeedsEnd(version, russian).c_str());
    } else {
        mapMetaData.m_displayName.concat(needsNewerEnd);
    }
    const std::optional<std::int64_t> version = formatVersionProbe.fileVersion(*bytes);
    fprintf(stderr,
            "[MapCache] '%s' needs a newer END: END map format version %d, this END reads up to %d\n",
            lowerFileName.str(),
            Int(version.value_or(0)),
            Int(end_map::Format::version));
    this->mapsOfNewerEnd[lowerFileName] = mapMetaData;
    return TRUE;
}

void MapCache::prepareUnseenMaps(const AsciiString& mapDir) {
    MapCache::iterator it = begin();
    for (; it != end(); ++it) {
        const AsciiString& mapName = it->first;

        if (mapName.startsWithNoCase(mapDir.str())) {
            it->second.m_doesExist = FALSE;
        }
    }
}

Bool MapCache::clearUnseenMaps(const AsciiString& mapDir) {
    Bool erasedSomething = FALSE;

    MapCache::iterator it = begin();
    while (it != end()) {
        MapCache::iterator next = it;
        ++next;

        const AsciiString& mapName = it->first;
        const MapMetaData& mapData = it->second;

        if (mapName.startsWithNoCase(mapDir.str()) && !mapData.m_doesExist) {
            erase(it);
            erasedSomething = TRUE;
        }

        it = next;
    }

    return erasedSomething;
}

void MapCache::loadMapsFromMapCacheINI(const AsciiString& mapDir) {
    INI ini;
    AsciiString fname = getCachePath(mapDir);

    if (TheFileSystem->doesFileExist(fname.str())) {
        ini.load(fname, INI_LOAD_OVERWRITE, nullptr);
    }
}

Bool MapCache::loadMapsFromDisk(const AsciiString& mapDir, Bool isOfficial, Bool filterByAllowedMaps) {
    prepareUnseenMaps(mapDir);
    // This read finds the folder's left out files again.
    forgetRejectedFiles(mapDir);

    FilenameList filepathList;
    FilenameListIter filepathIt;
    AsciiString toplevelPattern;
    toplevelPattern.format("%s%c", mapDir.str(), getNativePathSeparator());
    Bool mapListChanged = FALSE;
    AsciiString filenamepattern;
    filenamepattern.format("*.%s", getMapExtension().str());

    TheFileSystem->getFileListInDirectory(toplevelPattern, filenamepattern, filepathList, TRUE);

    // END map files too: Maps/<name>/<name>.endmap.
    filenamepattern.format("*%s", end_map::Format::extension.data());
    TheFileSystem->getFileListInDirectory(toplevelPattern, filenamepattern, filepathList, TRUE);

    filepathIt = filepathList.begin();

    for (; filepathIt != filepathList.end(); ++filepathIt) {
        FileInfo fileInfo;
        AsciiString filepathLower = *filepathIt;
        filepathLower.toLower();

        const char* szFilenameLower = getLastPathSeparator(filepathLower.str());
        if (!szFilenameLower) {
            DEBUG_CRASH(("Couldn't find / or \\ in map name!"));
            continue;
        }

        AsciiString filenameLower = szFilenameLower + 1;
        // The extension's length: .map or .endmap.
        const char* extensionLower = getExtension(filenameLower.str());
        const AsciiString extension = extensionLower != nullptr ? extensionLower : "";
        filenameLower.truncateBy(extensionLower != nullptr ? strlen(extensionLower) : 0);

        if (filterByAllowedMaps && m_allowedMaps.find(filenameLower) == m_allowedMaps.end()) {
            DEBUG_CRASH(("Map '%s' has been filtered out", filenameLower.str()));
            rejectedFileList.push_back(MapCatalogRejection{filepathLower, "not one of the maps -buildMapCache keeps"});
            continue;
        }

        // The map must sit in a folder of the same name
        const AsciiString fullMapFolderLower(filepathLower.str(), szFilenameLower - filepathLower.str());
        const char* lastMapFolderLower = getFileName(fullMapFolderLower.str());

        if (strcmp(lastMapFolderLower, filenameLower.str()) != 0) {
            DEBUG_CRASH(("Found map '%s' in wrong spot (%s)", filenameLower.str(), filepathLower.str()));
            AsciiString reason;
            reason.format("not in a folder of its own name: a map is <Maps>%c<name>%c<name>%s",
                          getNativePathSeparator(),
                          getNativePathSeparator(),
                          extension.str());
            rejectedFileList.push_back(MapCatalogRejection{filepathLower, reason});
            continue;
        }

        if (!TheFileSystem->getFileInfo(*filepathIt, &fileInfo)) {
            DEBUG_CRASH(("Could not get file info for map %s", filepathIt->str()));
            rejectedFileList.push_back(MapCatalogRejection{filepathLower, "its size and time could not be read"});
            continue;
        }

        mapListChanged |= addMap(mapDir, *filepathIt, filepathLower, fileInfo, isOfficial);
    }

    if (clearUnseenMaps(mapDir)) {
        mapListChanged = TRUE;
    }

    return mapListChanged;
}

// The name the map list shows, for a map just read and for one found in
// MapCache.ini alike: the label of WorldInfo's mapName in the game's strings, else in the map's own strings
// (an END map file holds them, an EA map has its map.str); the file name when there is no label; " (n)"
// for n start positions.
// Also the map's description and author (end_map::MapStringLabels), only from
// the map's own strings, so its strings are read for every map now, not only when the game's strings lack the name.
void MapCache::readMapTexts(MapMetaData& mapMetaData, const AsciiString& fname, const AsciiString& lowerFname) const {
    const EndMapSource endMapSource;
    if (isEndMapPath(lowerFname)) {
        // An END map file holds its strings.
        std::variant<end_map::MapContent, std::string> result = endMapSource.read(fname.str(), fname.str());
        if (const end_map::MapContent* mapContent = std::get_if<end_map::MapContent>(&result)) {
            TheGameText->initMapStrings(mapContent->mapStrings);
        }
    } else if (const std::optional<std::string> folder = endMapSource.sideFileFolder(fname.str())) {
        // The map.str next to the map, found where the game reads
        // it (EndMapSource::sideFileFolder, as GameLogic::loadMapINI cuts the map path) and read by
        // the converter's rule (initMapStringFile: a byte order mark means UTF-8). The path was
        // "<mapDir>\\<map path without .map>\\map.str", but the map path is already the whole
        // path, so no map.str was ever found and a map's own name showed as "MISSING: '<label>'".
        TheGameText->initMapStringFile(*folder + "\\map.str");
    }
    const auto mapString = [](std::string_view label) {
        Bool exists = FALSE;
        const AsciiString asciiLabel(label.data(), static_cast<int>(label.size()));
        UnicodeString text = TheGameText->fetch(asciiLabel, &exists);
        if (!exists) {
            text.clear();
        }
        return text;
    };
    if (mapMetaData.m_nameLookupTag.isEmpty()) {
        DEBUG_LOG(("Missing TheKey_mapName!"));
        AsciiString fileName = getFileName(fname.str());
        mapMetaData.title.translate(fileName);
    } else {
        mapMetaData.title = TheGameText->fetch(mapMetaData.m_nameLookupTag);
    }
    mapMetaData.description = mapString(end_map::MapStringLabels::description);
    mapMetaData.author = mapString(end_map::MapStringLabels::author);
    TheGameText->reset();

    mapMetaData.m_displayName = mapMetaData.title;
    if (mapMetaData.m_numPlayers >= 2) {
        UnicodeString extension;
        extension.format(L" (%d)", mapMetaData.m_numPlayers);
        mapMetaData.m_displayName.concat(extension);
    }
}

void MapCache::readSlotRules(MapMetaData& mapMetaData,
                             const AsciiString& fileName,
                             const AsciiString& lowerFileName) const {
    if (!isEndMapPath(lowerFileName)) {
        return;
    }
    const EndMapSource endMapSource;
    std::variant<end_map::MapContent, std::string> result = endMapSource.read(fileName.str(), fileName.str());
    if (end_map::MapContent* mapContent = std::get_if<end_map::MapContent>(&result)) {
        mapMetaData.mapSlots = std::move(mapContent->mapSlots);
        mapMetaData.mapRules = std::move(mapContent->mapRules);
    }
}

Bool MapCache::addMap(const AsciiString& mapDir,
                      const AsciiString& fname,
                      const AsciiString& lowerFname,
                      FileInfo& fileInfo,
                      Bool isOfficial) {
    MapCache::iterator it = find(lowerFname);
    if (it != end()) {
        // Found the map in our cache. Check to see if it has changed.
        const MapMetaData& md = it->second;

        // The file's own size and CRC (the END identity is computed
        // when asked for).
        if (md.legacySize == fileInfo.sizeLow && md.legacyCRC != 0) {
            // Force a lookup so that we don't display the English localization in all builds.
            // With the map's own strings, as when it is not cached: a user
            // map's name label is in its map.str or its END map file, not in the game's strings, so a cached
            // user map showed as "MISSING: '<label>'" from the second start on.
            readMapTexts(it->second, fname, lowerFname);
            it->second.m_doesExist = TRUE;

            //			DEBUG_LOG(("MapCache::addMap - found match for map %s", lowerFname.str()));
            return FALSE;  // OK, it checks out.
        }
        DEBUG_LOG(("%s didn't match file in MapCache", fname.str()));
        DEBUG_LOG(("size: %d / %d", fileInfo.sizeLow, md.legacySize));
        DEBUG_LOG(("time1: %d / %d", fileInfo.timestampHigh, md.m_timestamp.m_highTimeStamp));
        DEBUG_LOG(("time2: %d / %d", fileInfo.timestampLow, md.m_timestamp.m_lowTimeStamp));
    }

    DEBUG_LOG(("MapCache::addMap(): caching '%s' because '%s' was not found", fname.str(), lowerFname.str()));

    // A map that cannot be read (damaged, or a file of another program
    // named .map) is left out of the list; its metadata was read from a map that was not there.
    if (!loadMap(fname))  // Just load for querying the data, since we aren't playing this map.
    {
        resetMap();
        if (this->addMapOfNewerEnd(fname, lowerFname, isOfficial)) {
            return FALSE;
        }
        DEBUG_LOG(("MapCache::addMap(): '%s' is not a map that can be read, left out", fname.str()));
        rejectedFileList.push_back(
            MapCatalogRejection{lowerFname, "not a map the game can read (damaged or another kind of file)"});
        resetMap();
        return FALSE;
    }

    // The map is now loaded.  Pick out what we need.
    MapMetaData md;
    md.m_fileName = lowerFname;
    md.legacySize = fileInfo.sizeLow;
    md.m_filesize = 0;
    md.m_CRC = 0;
    md.m_isOfficial = isOfficial;
    md.m_doesExist = TRUE;
    md.m_waypoints.update();
    md.m_numPlayers = md.m_waypoints.m_numStartSpots;
    md.m_isMultiplayer = (md.m_numPlayers >= 2);
    md.m_timestamp.m_highTimeStamp = fileInfo.timestampHigh;
    md.m_timestamp.m_lowTimeStamp = fileInfo.timestampLow;
    md.m_supplyPositions = m_supplyPositions;
    md.m_techPositions = m_techPositions;
    md.legacyCRC = calcCRC(fname);

    Bool exists = false;
    AsciiString nameLookupTag = worldDict.getAsciiString(TheKey_mapName, &exists);
    md.m_nameLookupTag = nameLookupTag;
    readMapTexts(md, fname, lowerFname);
    this->readSlotRules(md, fname, lowerFname);
    DEBUG_LOG(("Map name is now '%ls'", md.m_displayName.str()));

    getExtent(&(md.m_extent));

    (*this)[lowerFname] = md;

    DEBUG_LOG(("  filesize = %d bytes", md.legacySize));
    DEBUG_LOG(("  displayName = %ls", md.m_displayName.str()));
    DEBUG_LOG(("  CRC = %X", md.legacyCRC));
    DEBUG_LOG(("  timestamp = %d", md.m_timestamp));
    DEBUG_LOG(("  isOfficial = %s", (md.m_isOfficial) ? "yes" : "no"));

    DEBUG_LOG(("  isMultiplayer = %s", (md.m_isMultiplayer) ? "yes" : "no"));
    DEBUG_LOG(("  numPlayers = %d", md.m_numPlayers));

    DEBUG_LOG(("  extent = (%2.2f,%2.2f) -> (%2.2f,%2.2f)",
               md.m_extent.lo.x,
               md.m_extent.lo.y,
               md.m_extent.hi.x,
               md.m_extent.hi.y));

    Coord3D pos;
    WaypointMap::iterator itw = md.m_waypoints.begin();
    for (; itw != md.m_waypoints.end(); ++itw) {
        pos = itw->second;
        DEBUG_LOG(("    waypoint %s: (%2.2f,%2.2f)", itw->first.str(), pos.x, pos.y));
    }

    resetMap();

    return TRUE;
}

MapCache* TheMapCache = nullptr;

// PUBLIC FUNCTIONS //////////////////////////////////////////////////////////////////////////////

Bool WouldMapTransfer(const AsciiString& mapName) {
    return mapName.startsWithNoCase(TheMapCache->getUserMapDir());
}

//-------------------------------------------------------------------------------------------------
struct MapListBoxData {
    MapListBoxData() :
        listbox(nullptr), numLength(0), numColumns(0), w(10), h(10), color(GameMakeColor(255, 255, 255, 255)),
        battleHonors(nullptr), easyImage(nullptr), mediumImage(nullptr), brutalImage(nullptr), maxBrutalImage(nullptr),
        mapToSelect(), selectionIndex(0)  // always select *something*
    {}

    GameWindow* listbox;
    Int numLength;
    Int numColumns;
    Int w;
    Int h;
    Color color;
    const SkirmishBattleHonors* battleHonors;
    const Image* easyImage;
    const Image* mediumImage;
    const Image* brutalImage;
    const Image* maxBrutalImage;
    AsciiString mapToSelect;
    Int selectionIndex;
};

//-------------------------------------------------------------------------------------------------
// The map list (MapCatalog) decides which maps a list shows; this adds one.
static Bool addMapToMapListbox(MapListBoxData& lbData, const AsciiString& mapName, const MapMetaData& mapMetaData) {
    UnicodeString mapDisplayName;
    /// @todo: mapDisplayName = TheGameText->fetch(mapMetaData.m_displayName.str());
    mapDisplayName = mapMetaData.m_displayName;

    Int index = -1;
    Int imageItemData = -1;
    if (lbData.numColumns > 1 && mapMetaData.m_isMultiplayer) {
        const Int numEasy = lbData.battleHonors->getEnduranceMedal(mapName.str(), SLOT_EASY_AI);
        const Int numMedium = lbData.battleHonors->getEnduranceMedal(mapName.str(), SLOT_MED_AI);
        const Int numBrutal = lbData.battleHonors->getEnduranceMedal(mapName.str(), SLOT_BRUTAL_AI);
        if (numBrutal) {
            const Int maxBrutalSlots = mapMetaData.m_numPlayers - 1;
            if (lbData.maxBrutalImage != nullptr && numBrutal == maxBrutalSlots) {
                index = GadgetListBoxAddEntryImage(lbData.listbox,
                                                   lbData.maxBrutalImage,
                                                   index,
                                                   0,
                                                   lbData.w,
                                                   lbData.h,
                                                   TRUE);
                imageItemData = 4;
            } else {
                index =
                    GadgetListBoxAddEntryImage(lbData.listbox, lbData.brutalImage, index, 0, lbData.w, lbData.h, TRUE);
                imageItemData = 3;
            }
        } else if (numMedium) {
            imageItemData = 2;
            index = GadgetListBoxAddEntryImage(lbData.listbox, lbData.mediumImage, index, 0, lbData.w, lbData.h, TRUE);
        } else if (numEasy) {
            imageItemData = 1;
            index = GadgetListBoxAddEntryImage(lbData.listbox, lbData.easyImage, index, 0, lbData.w, lbData.h, TRUE);
        } else {
            imageItemData = 0;
            index = GadgetListBoxAddEntryImage(lbData.listbox, nullptr, index, 0, lbData.w, lbData.h, TRUE);
        }
    }

    // A map of a newer END in grey: listed, not playable (MapMetaData::needsNewerEnd).
    Color color = lbData.color;
    if (mapMetaData.needsNewerEnd) {
        color = GameMakeColor(128, 128, 128, 255);
    }
    index = GadgetListBoxAddEntryText(lbData.listbox, mapDisplayName, color, index, lbData.numColumns - 1);
    DEBUG_ASSERTCRASH(index >= 0, ("Expects valid index"));

    if (mapName == lbData.mapToSelect) {
        lbData.selectionIndex = index;
    }

    // now set the char* as the item data.  this works because the map cache isn't being
    // modified while a map listbox is up.
    GadgetListBoxSetItemData(lbData.listbox, (void*)(mapName.str()), index);

    if (lbData.numColumns > 1) {
        GadgetListBoxSetItemData(lbData.listbox, (void*)imageItemData, index, 1);
    }

    // TheSuperHackers @performance Now stops processing when the list is full.
    if (index == lbData.numLength - 1) {
        return false;
    }

    return true;
}

//-------------------------------------------------------------------------------------------------
// The list box shows a map list of MapCatalog.
static Int
fillMapListbox(GameWindow* listbox, const std::vector<MapCatalogEntry>& entries, const AsciiString& mapToSelect) {
    if (TheMapCache == nullptr || listbox == nullptr) {
        return -1;
    }

    MapListBoxData lbData;
    lbData.listbox = listbox;
    lbData.numLength = GadgetListBoxGetListLength(listbox);
    lbData.numColumns = GadgetListBoxGetNumColumns(listbox);
    lbData.mapToSelect = mapToSelect;

    if (lbData.numColumns > 1) {
        lbData.easyImage = TheMappedImageCollection->findImageByName("Star-Bronze");
        lbData.mediumImage = TheMappedImageCollection->findImageByName("Star-Silver");
        lbData.brutalImage = TheMappedImageCollection->findImageByName("Star-Gold");
        lbData.maxBrutalImage = TheMappedImageCollection->findImageByName("RedYell_Star");
        lbData.battleHonors = new SkirmishBattleHonors;

        lbData.w = lbData.brutalImage ? lbData.brutalImage->getImageWidth() : 10;
        lbData.w = min(GadgetListBoxGetColumnWidth(listbox, 0), lbData.w);
        lbData.h = lbData.w;
    }

    for (const MapCatalogEntry& entry: entries) {
        if (!addMapToMapListbox(lbData, entry.fileName, *entry.metaData)) {
            break;
        }
    }

    delete lbData.battleHonors;
    lbData.battleHonors = nullptr;

    GadgetListBoxSetSelected(listbox, &lbData.selectionIndex, 1);

    if (lbData.selectionIndex >= 0) {
        Int topIndex = GadgetListBoxGetTopVisibleEntry(listbox);
        Int bottomIndex = GadgetListBoxGetBottomVisibleEntry(listbox);
        Int rowsOnScreen = bottomIndex - topIndex;

        if (lbData.selectionIndex >= bottomIndex) {
            Int newTop = max(0, lbData.selectionIndex - max(1, rowsOnScreen / 2));
            //The trouble is that rowsOnScreen/2 can be zero if bottom is 1 and top is zero
            GadgetListBoxSetTopVisibleEntry(listbox, newTop);
        }
    }

    return lbData.selectionIndex;
}

//-------------------------------------------------------------------------------------------------
/** Load the listbox with all the map files available to play */
//-------------------------------------------------------------------------------------------------
Int populateMapListboxNoReset(GameWindow* listbox, Bool useSystemMaps, Bool isMultiplayer, AsciiString mapToSelect) {
    if (TheMapCache == nullptr) {
        return -1;
    }
    const MapCatalog mapCatalog(*TheMapCache);
    return fillMapListbox(listbox, mapCatalog.list(std::nullopt, useSystemMaps, isMultiplayer), mapToSelect);
}

//-------------------------------------------------------------------------------------------------
/** Load the listbox with all the map files available to play */
//-------------------------------------------------------------------------------------------------
Int populateMapListbox(GameWindow* listbox, Bool useSystemMaps, Bool isMultiplayer, AsciiString mapToSelect) {
    if (!TheMapCache) {
        return -1;
    }

    if (!listbox) {
        return -1;
    }

    // reset the listbox content
    GadgetListBoxReset(listbox);

    return populateMapListboxNoReset(listbox, useSystemMaps, isMultiplayer, mapToSelect);
}

Int populateMapListboxNoReset(GameWindow* listbox, MapListTab tab, Bool isMultiplayer, AsciiString mapToSelect) {
    if (TheMapCache == nullptr) {
        return -1;
    }
    const Bool useSystemMaps = tab != MapListTab::UnofficialMaps;
    const MapCatalog mapCatalog(*TheMapCache);
    return fillMapListbox(listbox, mapCatalog.list(tab, useSystemMaps, isMultiplayer), mapToSelect);
}

Int populateMapListbox(GameWindow* listbox, MapListTab tab, Bool isMultiplayer, AsciiString mapToSelect) {
    if (TheMapCache == nullptr || listbox == nullptr) {
        return -1;
    }
    GadgetListBoxReset(listbox);
    return populateMapListboxNoReset(listbox, tab, isMultiplayer, mapToSelect);
}

Int populateSkirmishMapListbox(GameWindow* listbox, MapListTab tab, AsciiString mapToSelect) {
    if (TheMapCache == nullptr || listbox == nullptr) {
        return -1;
    }
    GadgetListBoxReset(listbox);
    const MapCatalog mapCatalog(*TheMapCache);
    return fillMapListbox(listbox, mapCatalog.skirmishList(tab), mapToSelect);
}

//-------------------------------------------------------------------------------------------------
/** Validate a map */
//-------------------------------------------------------------------------------------------------
Bool isValidMap(AsciiString mapName, Bool isMultiplayer) {
    if (!TheMapCache || mapName.isEmpty()) {
        return FALSE;
    }
    TheMapCache->updateCache();

    mapName.toLower();
    MapCache::iterator it = TheMapCache->find(mapName);
    if (it != TheMapCache->end()) {
        if (isMultiplayer == it->second.m_isMultiplayer) {
            return TRUE;
        }
    }

    return FALSE;
}

//-------------------------------------------------------------------------------------------------
/** Find a valid map */
//-------------------------------------------------------------------------------------------------
AsciiString getDefaultMap(Bool isMultiplayer) {
    if (!TheMapCache) {
        return AsciiString::TheEmptyString;
    }
    TheMapCache->updateCache();

    MapCache::iterator it = TheMapCache->begin();
    for (; it != TheMapCache->end(); ++it) {
        if (isMultiplayer == it->second.m_isMultiplayer) {
            return it->first;
        }
    }

    return AsciiString::TheEmptyString;
}

AsciiString getDefaultOfficialMap() {
    if (!TheMapCache) {
        return AsciiString::TheEmptyString;
    }
    TheMapCache->updateCache();

    MapCache::iterator it = TheMapCache->begin();
    for (; it != TheMapCache->end(); ++it) {
        if (it->second.m_isMultiplayer && it->second.m_isOfficial) {
            return it->first;
        }
    }
    return AsciiString::TheEmptyString;
}

Bool isOfficialMap(AsciiString mapName) {
    if (!TheMapCache || mapName.isEmpty()) {
        return FALSE;
    }
    TheMapCache->updateCache();
    mapName.toLower();
    MapCache::iterator it = TheMapCache->find(mapName);
    if (it != TheMapCache->end()) {
        return it->second.m_isOfficial;
    }
    return FALSE;
}

const MapMetaData* MapCache::findMap(AsciiString mapName) {
    mapName.toLower();
    MapCache::iterator it = find(mapName);
    if (it == end()) {
        return nullptr;
    }
    // The END identity of the map as its files are now.
    computeEndIdentity(it->second);
    return &(it->second);
}

const MapMetaData* MapCache::addMapFile(const AsciiString& fileName) {
    FileInfo fileInfo;
    if (!TheFileSystem->getFileInfo(fileName, &fileInfo)) {
        return nullptr;
    }
    AsciiString lowerFileName = fileName;
    lowerFileName.toLower();
    const char* fileNameStart = getLastPathSeparator(fileName.str());
    const AsciiString mapFolder =
        fileNameStart != nullptr ? AsciiString(fileName.str(), Int(fileNameStart - fileName.str())) : AsciiString();
    this->addMap(mapFolder, fileName, lowerFileName, fileInfo, FALSE);
    return this->findMap(fileName);
}

// The map's END identity: the digest of its END map content
// (an EA map converted with its side files), unless it was checked since the last updateCache or none of its files
// changed since it was computed (MapIdentitySources: their size and time).
void MapCache::computeEndIdentity(MapMetaData& mapMetaData) {
    const MapIdentityRecord* mapIdentityRecord = this->storedIdentity(mapMetaData.m_fileName);
    switch (this->mapIdentityCheck.check(mapMetaData.m_fileName.str(), mapMetaData.endIdentity, mapIdentityRecord)) {
        case MapIdentityCheck::Action::keep:
            return;
        case MapIdentityCheck::Action::takeStored:
            mapMetaData.m_CRC = mapIdentityRecord->crc;
            mapMetaData.m_filesize = mapIdentityRecord->size;
            ++this->endIdentityCounts.stored;
            return;
        case MapIdentityCheck::Action::compute:
            break;
    }
    ++this->endIdentityCounts.computed;
    mapMetaData.m_CRC = 0;
    mapMetaData.m_filesize = 0;

    const EndMapSource endMapSource;
    std::variant<end_map::MapContent, std::string> result =
        endMapSource.read(mapMetaData.m_fileName.str(), mapMetaData.m_fileName.str());
    if (const std::string* error = std::get_if<std::string>(&result)) {
        DEBUG_LOG(("MapCache::computeEndIdentity - '%s': %s", mapMetaData.m_fileName.str(), error->c_str()));
        return;
    }
    const end_map::ContentDigester contentDigester;
    const end_map::ContentDigest contentDigest = contentDigester.digest(std::get<end_map::MapContent>(result));
    mapMetaData.m_CRC = contentDigest.crc;
    mapMetaData.m_filesize = UnsignedInt(contentDigest.size);
    this->rememberIdentity(mapMetaData);
    DEBUG_LOG(("MapCache::computeEndIdentity - '%s': CRC %X, size %u (legacy CRC %X, size %u)",
               mapMetaData.m_fileName.str(),
               mapMetaData.m_CRC,
               mapMetaData.m_filesize,
               mapMetaData.legacyCRC,
               mapMetaData.legacySize));
}

std::optional<MapListTab> MapCache::findMapTab(const AsciiString& mapName) {
    const MapMetaData* mapMetaData = findMap(mapName);
    if (mapMetaData == nullptr) {
        return std::nullopt;
    }
    const MapListTabs mapListTabs;
    return mapListTabs.tabOf(mapMetaData->m_isOfficial, isEndMapPath(mapMetaData->m_fileName));
}

Bool MapCache::isEndMapPath(const AsciiString& mapPath) {
    const char* extension = getExtension(mapPath.str());
    return extension != nullptr && stricmp(extension, end_map::Format::extension.data()) == 0;
}

const MapMetaData* MapCache::findMapByIdentity(UnsignedInt crc, UnsignedInt size) {
    const MapMetaData* found = this->findMapByIdentityAmongMaps(crc, size);
    this->saveStoredIdentities();
    return found;
}

const MapCache::EndIdentityCounts& MapCache::getEndIdentityCounts() const {
    return this->endIdentityCounts;
}

const MapMetaData* MapCache::findMapByIdentityAmongMaps(UnsignedInt crc, UnsignedInt size) {
    // The legacy identity of EA maps: cheap, it is in the cache already.
    const MapMetaData* crcMatch = nullptr;
    for (MapCache::const_iterator it = begin(); it != end(); ++it) {
        if (isEndMapPath(it->second.m_fileName) || it->second.legacyCRC != crc) {
            continue;
        }
        if (it->second.legacySize == size) {
            return &it->second;
        }
        if (crcMatch == nullptr) {
            crcMatch = &it->second;
        }
    }
    if (crcMatch != nullptr) {
        return crcMatch;
    }

    // The END identity of every map, computed where it is not known yet.
    for (MapCache::iterator it = begin(); it != end(); ++it) {
        computeEndIdentity(it->second);
        if (it->second.m_CRC != crc) {
            continue;
        }
        if (it->second.m_filesize == size) {
            return &it->second;
        }
        if (crcMatch == nullptr) {
            crcMatch = &it->second;
        }
    }
    return crcMatch;
}

const MapIdentityRecord* MapCache::storedIdentity(const AsciiString& mapPath) {
    if (this->mapIdentityStore == nullptr) {
        // Identities of this build only, and none of a build with changes not committed.
        std::string build;
        if (!GitUncommittedChanges && GitShortSHA1[0] != '\0') {
            build = std::format("{} {} {}",
                                std::string_view(GitShortSHA1),
                                end_map::EaMapConverter::version,
                                end_map::Format::version);
        }
        std::optional<std::filesystem::path> filePath;
        if (const std::optional<std::filesystem::path> userCacheDirectory = Platform::GetUserCacheDirectory()) {
            filePath = *userCacheDirectory / "endmap" / "identities.txt";
        }
        this->mapIdentityStore = std::make_unique<MapIdentityStore>(std::move(filePath), std::move(build));
        this->storedIdentities = this->mapIdentityStore->load();
    }
    const auto found = this->storedIdentities.find(std::string_view(mapPath.str()));
    if (found == this->storedIdentities.end()) {
        return nullptr;
    }
    return &found->second;
}

void MapCache::rememberIdentity(const MapMetaData& mapMetaData) {
    if (this->mapIdentityStore == nullptr) {
        return;
    }
    MapIdentityRecord mapIdentityRecord;
    mapIdentityRecord.mapPath = mapMetaData.m_fileName.str();
    mapIdentityRecord.sources = mapMetaData.endIdentity.sources;
    mapIdentityRecord.crc = mapMetaData.m_CRC;
    mapIdentityRecord.size = mapMetaData.m_filesize;
    std::string mapPath = mapIdentityRecord.mapPath;
    this->storedIdentities[std::move(mapPath)] = std::move(mapIdentityRecord);
    this->storedIdentitiesChanged = true;
}

void MapCache::saveStoredIdentities() {
    // Not for a cache that writes no files (-listMaps changes nothing while the game runs).
    if (!this->storedIdentitiesChanged || this->mapIdentityStore == nullptr || !this->writesCacheFiles) {
        return;
    }
    this->storedIdentitiesChanged = false;
    // Only the maps there are now: a map deleted or renamed is not kept for ever.
    std::erase_if(this->storedIdentities, [this](const auto& item) {
        return this->find(AsciiString(item.first.c_str())) == this->end();
    });
    this->mapIdentityStore->save(this->storedIdentities);
}

// ------------------------------------------------------------------------------------------------
/** A map's preview as the game shows it: an END map file's own (map_files,
	* preview.tga, added 01/12/2026), an EA map's <name>.tga next to it (in an archive or a folder), enlarged and
	* sharpened when it is small (GameClient/MapPreviewUpscaler.h). Nothing when the map has none. It replaces EA's
	* copyFromBigToDir, which copied the .tga as it was through a NEW buffer. */
// ------------------------------------------------------------------------------------------------
static std::optional<std::string>
readMapPreview(const AsciiString& mapName, const AsciiString& tgaName, Bool isEndMap) {
    const EndMapSource endMapSource;
    std::optional<std::string> bytes;
    if (isEndMap) {
        std::variant<end_map::MapContent, std::string> result = endMapSource.read(mapName.str(), mapName.str());
        if (const end_map::MapContent* mapContent = std::get_if<end_map::MapContent>(&result)) {
            for (const end_map::MapFileRow& mapFileRow: mapContent->mapFiles) {
                if (mapFileRow.name == end_map::MapFileNames::preview) {
                    bytes = std::string(mapFileRow.bytes.begin(), mapFileRow.bytes.end());
                    break;
                }
            }
        }
    } else {
        bytes = endMapSource.readFile(tgaName.str());
    }
    if (!bytes) {
        return std::nullopt;
    }
    const MapPreviewUpscaler mapPreviewUpscaler;
    return mapPreviewUpscaler.upscaled(*bytes);
}

static Bool writeMapPreview(const AsciiString& outfile, std::string_view bytes) {
    File* file = TheFileSystem->openFile(outfile.str(), File::WRITE | File::CREATE | File::BINARY);
    if (file == nullptr) {
        return FALSE;
    }
    const Int size = static_cast<Int>(bytes.size());
    const Bool writeOk = file->write(bytes.data(), size) == size;
    file->close();
    return writeOk;
}

Image* getMapPreviewImage(AsciiString mapName) {
    if (!TheGlobalData) {
        return nullptr;
    }
    DEBUG_LOG(("%s Map Name", mapName.str()));
    AsciiString tgaName = mapName;
    AsciiString name;
    AsciiString tempName;
    // The extension's length: ".map" or ".endmap".
    const char* mapExtension = getExtension(mapName.str());
    tgaName.truncateBy(mapExtension != nullptr ? strlen(mapExtension) : 0);
    const Bool isEndMap = MapCache::isEndMapPath(mapName);
    name = tgaName;
    tgaName.concat(".tga");

    AsciiString portableName = TheGameState->realMapPathToPortableMapPath(name);
    tempName.set(AsciiString::TheEmptyString);
    for (Int i = 0; i < portableName.getLength(); ++i) {
        char c = portableName.getCharAt(i);
        if (isPathSeparator(c) || c == ':') {
            tempName.concat('_');
        } else {
            tempName.concat(c);
        }
    }

    name = tempName;
    name.concat(".tga");

    // copy file over
    // copy source tgaName, to name

    Image* image = (Image*)TheMappedImageCollection->findImageByName(tempName);
    if (!image) {

        if (!isEndMap && !TheFileSystem->doesFileExist(tgaName.str())) {
            return nullptr;
        }
        AsciiString mapPreviewDir;
        mapPreviewDir.format(MAP_PREVIEW_DIR_PATH, TheGlobalData->getPath_UserData().str());
        TheFileSystem->createDirectory(mapPreviewDir);

        mapPreviewDir.concat(name);

        const std::optional<std::string> preview = readMapPreview(mapName, tgaName, isEndMap);
        const std::optional<MapPreviewPicture> picture =
            preview ? MapPreviewUpscaler().decode(*preview) : std::optional<MapPreviewPicture>();

        if (preview && writeMapPreview(mapPreviewDir, *preview)) {
            image = newInstance(Image);
            image->setName(tempName);
            //image->setFullPath("mission.tga");
            image->setFilename(name);
            image->setStatus(IMAGE_STATUS_NONE);
            Region2D uv;
            uv.hi.x = 1.0f;
            uv.hi.y = 1.0f;
            uv.lo.x = 0.0f;
            uv.lo.y = 0.0f;
            image->setUV(&uv);
            // The preview's own size (END's are 512 x 512, EA's enlarged).
            image->setTextureHeight(picture ? picture->height : 128);
            image->setTextureWidth(picture ? picture->width : 128);
            TheMappedImageCollection->addImage(image);
        } else {
            image = nullptr;
        }
    }

    return image;

    /*
	// sanity
	if( mapName.isEmpty() )
		return nullptr;
	Region2D uv;
	mapPreviewImage = TheMappedImageCollection->findImageByName("MapPreview");
	if(mapPreviewImage)
		deleteInstance(mapPreviewImage);

	mapPreviewImage = TheMappedImageCollection->newImage();
	mapPreviewImage->setName("MapPreview");
	mapPreviewImage->setStatus(IMAGE_STATUS_RAW_TEXTURE);
// allocate our terrain texture
	TextureClass * texture = new TextureClass( size.x, size.y,
																			 WW3D_FORMAT_X8R8G8B8, MIP_LEVELS_1 );
	uv.lo.x = 0.0f;
	uv.lo.y = 1.0f;
	uv.hi.x = 1.0f;
	uv.hi.y = 0.0f;
	mapPreviewImage->setStatus( IMAGE_STATUS_RAW_TEXTURE );
	mapPreviewImage->setRawTextureData( texture );
	mapPreviewImage->setUV( &uv );
	mapPreviewImage->setTextureWidth( size.x );
	mapPreviewImage->setTextureHeight( size.y );
	mapPreviewImage->setImageSize( &size );


	CachedFileInputStream theInputStream;
	if (theInputStream.open(AsciiString(mapName.str())))
	{
		ChunkInputStream *pStrm = &theInputStream;
		pStrm->absoluteSeek(0);
		DataChunkInput file( pStrm );
		if (file.isValidFileType()) {
			// Backwards compatible files aren't valid data chunk files.
			// Read the waypoints.
			file.registerParser( "MapPreview", AsciiString::TheEmptyString, parseMapPreviewChunk );
			if (!file.parse(nullptr)) {
				DEBUG_CRASH(("Unable to read MapPreview info."));
				deleteInstance(mapPreviewImage);
				return nullptr;
			}
		}
		theInputStream.close();
	}
	else
	{
		deleteInstance(mapPreviewImage);
		return nullptr;
	}


	return mapPreviewImage;

*/
    return nullptr;
}

Bool parseMapPreviewChunk(DataChunkInput& file, DataChunkInfo* info, void* userData) {
    /*
	ICoord2D size;

	SurfaceClass *surface;
	size.x = file.readInt();
	size.y = file.readInt();


	surface = (TextureClass *)mapPreviewImage->getRawTextureData()->Get_Surface_Level();
	//texture->Get_Surface_Level();

	DEBUG_LOG(("BeginMapPreviewInfo"));
	int pitch;
	void *pBits = surface->Lock(&pitch);
	const unsigned int bytesPerPixel = surface->Get_Bytes_Per_Pixel();
	UnsignedInt *buffer = new UnsignedInt[size.x * size.y];
	Int x,y;
	for (y=0; y<size.y; y++) {
		for(x = 0; x< size.x; x++)
		{
			surface->Draw_Pixel( x, y, file.readInt(), bytesPerPixel, pBits, pitch );
			buffer[y + x] = file.readInt();
			DEBUG_LOG(("x:%d, y:%d, %X", x, y, buffer[y + x]));
		}
	}
	mapPreviewImage->setRawTextureData(buffer);
	DEBUG_ASSERTCRASH(file.atEndOfChunk(), ("Unexpected data left over."));
	DEBUG_LOG(("EndMapPreviewInfo"));
	surface->Unlock();
	REF_PTR_RELEASE(surface);
	return true;
*/
    return FALSE;
}

void findDrawPositions(Int startX, Int startY, Int width, Int height, Region3D extent, ICoord2D* ul, ICoord2D* lr) {

    Real ratioWidth;
    Real ratioHeight;
    Coord2D radar;
    ratioWidth = extent.width() / (width * 1.0f);
    ratioHeight = extent.height() / (height * 1.0f);

    if (ratioWidth >= ratioHeight) {
        radar.x = extent.width() / ratioWidth;
        radar.y = extent.height() / ratioWidth;
        ul->x = 0;
        ul->y = (height - radar.y) / 2.0f;
        lr->x = radar.x;
        lr->y = height - ul->y;
    } else {
        radar.x = extent.width() / ratioHeight;
        radar.y = extent.height() / ratioHeight;
        ul->x = (width - radar.x) / 2.0f;
        ul->y = 0;
        lr->x = width - ul->x;
        lr->y = radar.y;
    }

    // make them pixel positions
    ul->x += startX;
    ul->y += startY;
    lr->x += startX;
    lr->y += startY;
}
