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

// FILE: MapUtil.h /////////////////////////////////////////////////////////
// Author: Matt Campbell, December 2001
// Description: Map utility/convenience routines
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "Common/AsciiString.h"
#include "Common/UnicodeString.h"

#include "Common/STLTypedefs.h"
#include "GameClient/MapCatalogRejection.h"
#include "GameClient/MapListTab.h"

#include <map>
#include <optional>
#include <vector>

class GameWindow;
class AsciiString;
struct Coord3D;
struct FileInfo;
class Image;
class DataChunkInput;
struct DataChunkInfo;
// This matches the windows timestamp.
enum { SUPPLY_TECH_SIZE = 15 };
// GeneralsX @refactor fnc12 08/12/2026 using, not typedef.
using ICoord2DList = std::list<ICoord2D>;

class TechAndSupplyImages {
  public:
    ICoord2DList m_techPosList;
    ICoord2DList m_supplyPosList;
};

struct WinTimeStamp {
    UnsignedInt m_lowTimeStamp;
    UnsignedInt m_highTimeStamp;
};

class WaypointMap : public std::map<AsciiString, Coord3D> {
  public:
    void update();  ///< returns the number of multiplayer start spots found
    Int m_numStartSpots;
};

// GeneralsX @refactor fnc12 16/12/2026 using, not typedef.
using Coord3DList = std::list<Coord3D>;

class MapMetaData {
  public:
    UnicodeString m_displayName;
    AsciiString m_nameLookupTag;
    Region3D m_extent;
    Int m_numPlayers;

    Bool m_isMultiplayer;
    Bool m_isOfficial;
    Bool m_doesExist;  ///< Flag to indicate whether the map physically exists. Should be true.

    // GeneralsX @feature fnc12 01/12/2026 The map's identity is its END identity
    // (docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md 7.3, 7.5): the CRC and length of the canonical
    // content of its END map content, for an EA map of the content converted from the .map and its side
    // files, so a changed map.ini is another map. MapCache::findMap computes it when it is asked for
    // (it is not in MapCache.ini, whose format stays as it is) and MapCache::updateCache forgets it, so
    // it always covers the files as they are now. What the lobby (MC=, MS=) and replay headers carry.
    UnsignedInt m_filesize;
    UnsignedInt m_CRC;
    Bool hasEndIdentity = FALSE;

    // GeneralsX @feature fnc12 01/12/2026 The identity the engine always had: the size and CRC of the
    // map file itself (MapCache.ini's fileSize and fileCRC). For an EA map it finds the map of a replay
    // or lobby that carries it (MapCache::findMapByIdentity); for any map it tells the cache whether the
    // file changed since its metadata was read.
    UnsignedInt legacySize = 0;
    UnsignedInt legacyCRC = 0;

    WinTimeStamp m_timestamp;

    WaypointMap m_waypoints;
    Coord3DList m_supplyPositions;
    Coord3DList m_techPositions;
    AsciiString m_fileName;
    // GeneralsX @feature fnc12 16/12/2026 What the map dialog shows under the preview (GameClient/MapSelectDialog.h):
    // the map's name without the " (n)" of its players, and its description and author from the map's own strings
    // (end_map::MapStringLabels; empty when it has none, as EA's maps). Read with the display name, not kept in
    // MapCache.ini.
    UnicodeString title;
    UnicodeString description;
    UnicodeString author;
    // END @feature fnc12 17/12/2026 A map of a newer END (its END map format version is newer than this build reads,
    // end_map::FormatVersionRule): the lists show it by its folder's name with "needs a newer END" and it cannot be
    // chosen. Only in MapCache::newerEndMaps, never in the cache itself, so nothing that plays a map finds it.
    Bool needsNewerEnd = FALSE;
};

// TheSuperHackers @performance xezon 02/11/2025 Simplifies and improves the implementation of MapCache
// to prevent expensive reoccurring redundant map cache reads.

class MapCache : public std::map<AsciiString, MapMetaData> {
    // GeneralsX @refactor fnc12 07/12/2026 using, not typedef.
    using MapNameSet = std::set<AsciiString>;

  public:
    MapCache() :
        m_doCreateStandardMapCacheINI(TRUE), m_doLoadStandardMapCacheINI(TRUE), m_doLoadUserMapCacheINI(TRUE) {}

    void updateCache();

    AsciiString getMapDir() const;
    AsciiString getUserMapDir() const;
    AsciiString getMapExtension() const;

    const MapMetaData* findMap(AsciiString mapName);

    // GeneralsX @feature fnc12 01/12/2026 The map whose identity is crc and size, for a replay or game
    // whose map path is not in the cache: first an EA map with that legacy identity (retail and older
    // replays carry it), then any map with that END identity. A map whose CRC matches is taken when
    // none matches both. Nothing when none matches.
    const MapMetaData* findMapByIdentity(UnsignedInt crc, UnsignedInt size);

    // GeneralsX @feature fnc12 01/12/2026 Whether a map path names an END map file (.endmap).
    static Bool isEndMapPath(const AsciiString& mapPath);

    // GeneralsX @feature fnc12 14/12/2026 The map dialog's tab that lists this map (GameClient/MapListTabs.h); nothing for
    // a map the cache does not know.
    std::optional<MapListTab> findMapTab(const AsciiString& mapName);

    // allow us to create a set of shippable maps to be in mapcache.ini.  For use with -buildMapCache.
    // GeneralsX @feature fnc12 15/12/2026 The map files the last read of each folder found and left out, with the reason
    // (wrong folder, not a map the game can read): what the map lists (GameClient/MapCatalog.h) report as rejected.
    const std::vector<MapCatalogRejection>& rejectedFiles() const {
        return rejectedFileList;
    }

    // END @feature fnc12 17/12/2026 The maps of a newer END the last read of each folder found (MapMetaData::needsNewerEnd),
    // by their lower case path: what the map lists show as not playable.
    const std::map<AsciiString, MapMetaData>& newerEndMaps() const;
    // The map of a newer END at that path; nothing when the map is not one.
    const MapMetaData* findMapOfNewerEnd(AsciiString mapName) const;

    // GeneralsX @feature fnc12 15/12/2026 FALSE: updateCache writes no MapCache.ini. -listMaps (Common/MapListReport.h)
    // reads the player's folders and changes nothing in them, also while the game runs.
    void setWritesCacheFiles(Bool writes) {
        writesCacheFiles = writes;
    }

    void addShippingMap(AsciiString mapName) {
        mapName.toLower();
        m_allowedMaps.insert(mapName);
    }

  private:
    static AsciiString getCachePath(const AsciiString& mapDir);
    // GeneralsX @feature fnc12 15/12/2026 Drops the rejected files of a folder before it is read again.
    void forgetRejectedFiles(const AsciiString& mapDir);
    void prepareUnseenMaps(const AsciiString& mapDir);
    Bool clearUnseenMaps(const AsciiString& mapDir);
    void loadMapsFromMapCacheINI(const AsciiString& mapDir);
    Bool loadMapsFromDisk(const AsciiString& mapDir,
                          Bool isOfficial,
                          Bool filterByAllowedMaps = FALSE);  // returns true if we needed to (re)parse a map
    // GeneralsX @feature fnc12 08/12/2026 END's official maps: the END map files (<mapDir>\<name>\<name>.endmap) of the
    // archives END brings (EndMaps.big, BIGFileSystem::loadEndArchives), listed among the official maps like EA's, which
    // come from the archives' MapCache.ini. Read again at each update (a map already in the cache is not reloaded).
    void loadEndMapsFromArchives(const AsciiString& mapDir);
    Bool addMap(const AsciiString& mapDir,
                const AsciiString& fname,
                const AsciiString& lowerFname,
                FileInfo& fileInfo,
                Bool isOfficial);  ///< returns true if it had to (re)parse the map
    // END @feature fnc12 17/12/2026 Keeps a map file of a newer END (newerEndMaps); FALSE for any other file.
    Bool addMapOfNewerEnd(const AsciiString& fname, const AsciiString& lowerFname, Bool isOfficial);
    void writeCacheINI(const AsciiString& mapDir);
    // GeneralsX @feature fnc12 16/12/2026 The map's texts from its name label (m_nameLookupTag) and its own strings:
    // m_displayName, title, description, author.
    void readMapTexts(MapMetaData& mapMetaData, const AsciiString& fname, const AsciiString& lowerFname) const;
    void computeEndIdentity(MapMetaData& mapMetaData);

    // GeneralsX @refactor fnc12 01/12/2026 No m_ prefix.
    static const char* const mapCacheName;

    MapNameSet m_allowedMaps;
    Bool m_doCreateStandardMapCacheINI;
    Bool m_doLoadStandardMapCacheINI;
    Bool m_doLoadUserMapCacheINI;
    std::vector<MapCatalogRejection> rejectedFileList;
    // END @feature fnc12 17/12/2026 The maps of a newer END (newerEndMaps).
    std::map<AsciiString, MapMetaData> mapsOfNewerEnd;
    Bool writesCacheFiles = TRUE;
};

extern MapCache* TheMapCache;
extern TechAndSupplyImages TheSupplyAndTechImageLocations;

// TheSuperHackers @refactor xezon 28/11/2025 Refactors the map list population implementation
// by breaking it into smaller pieces to make it more maintainable.

Int populateMapListbox(
    GameWindow* listbox,
    Bool useSystemMaps,
    Bool isMultiplayer,
    AsciiString mapToSelect = AsciiString::
        TheEmptyString);  /// Read a list of maps from the run directory and fill in the listbox.  Return the selected index
Int populateMapListboxNoReset(
    GameWindow* listbox,
    Bool useSystemMaps,
    Bool isMultiplayer,
    AsciiString mapToSelect = AsciiString::
        TheEmptyString);  /// Read a list of maps from the run directory and fill in the listbox.  Return the selected index
// GeneralsX @feature fnc12 14/12/2026 The maps of one tab of the map dialog (GameClient/MapListTabs.h): END's own maps,
// EA's official maps without END's, or the user data folder's maps. Return the selected index.
Int populateMapListbox(GameWindow* listbox,
                       MapListTab tab,
                       Bool isMultiplayer,
                       AsciiString mapToSelect = AsciiString::TheEmptyString);
Int populateMapListboxNoReset(GameWindow* listbox,
                              MapListTab tab,
                              Bool isMultiplayer,
                              AsciiString mapToSelect = AsciiString::TheEmptyString);
// GeneralsX @feature fnc12 15/12/2026 The Skirmish map dialog's list of a tab (MapCatalog::skirmishList). Return the
// selected index.
Int populateSkirmishMapListbox(GameWindow* listbox,
                               MapListTab tab,
                               AsciiString mapToSelect = AsciiString::TheEmptyString);
Bool isValidMap(AsciiString mapName, Bool isMultiplayer);  /// Validate a map
Image* getMapPreviewImage(AsciiString mapName);
AsciiString getDefaultMap(Bool isMultiplayer);  /// Find a valid map
AsciiString getDefaultOfficialMap();
Bool isOfficialMap(AsciiString mapName);
Bool parseMapPreviewChunk(DataChunkInput& file, DataChunkInfo* info, void* userData);
void findDrawPositions(Int startX, Int startY, Int width, Int height, Region3D extent, ICoord2D* ul, ICoord2D* lr);
Bool WouldMapTransfer(const AsciiString& mapName);
