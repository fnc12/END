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

#include "Common/MapFileStamp.h"
#include "Common/MapFileStampsImpl.h"
#include "Common/MapIdentityCheck.h"
#include "Common/MapIdentitySources.h"
#include "Common/MapIdentityText.h"
#include "Common/STLTypedefs.h"
#include "GameClient/MapCatalogRejection.h"
#include "GameClient/MapListTab.h"
#include "end_map/map_rule_row.h"
#include "end_map/map_slot_row.h"

#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <vector>

class GameWindow;
class AsciiString;
struct Coord3D;
struct FileInfo;
class Image;
class MapIdentityStore;
class DataChunkInput;
struct DataChunkInfo;
// This matches the windows timestamp.
enum { SUPPLY_TECH_SIZE = 15 };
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
    void update();  ///< finds the start spots and counts them in m_numStartSpots
    Int m_numStartSpots;
};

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

    // The map's identity is its END identity
    // (docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md 7.3, 7.5): the CRC and length of the canonical
    // content of its END map content, for an EA map of the content converted from the .map and its side
    // files, so a changed map.ini is another map. MapCache::findMap computes it when it is asked for
    // (it is not in MapCache.ini, whose format stays as it is). What the lobby (MC=, MS=) and replay headers carry.
    UnsignedInt m_filesize;
    UnsignedInt m_CRC;
    // Whether the identity was checked against the map's files since the last MapCache::updateCache, and the stamps
    // (size and time) of the files it was computed from. The identity is computed again only when the files' stamps
    // differ from these: reading, converting and digesting every map at each update took 2.3 s each time the replay
    // list opened (card 1195, MapIdentityCheck).
    MapIdentityCheck::State endIdentity;

    // The identity the engine always had: the size and CRC of the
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
    // What the map dialog shows under the preview (GameClient/MapSelectDialog.h):
    // the map's name without the " (n)" of its players, and its description and author from the map's own strings
    // (end_map::MapStringLabels; empty when it has none, as EA's maps). Read with the display name, not kept in
    // MapCache.ini.
    UnicodeString title;
    UnicodeString description;
    UnicodeString author;
    // A map of a newer END (its END map format version is newer than this build reads,
    // end_map::FormatVersionRule): the lists show it by its folder's name with "needs a newer END" and it cannot be
    // chosen. Only in MapCache::newerEndMaps, never in the cache itself, so nothing that plays a map finds it.
    Bool needsNewerEnd = FALSE;
    // The map's slot rules and map rules (the map_slots and map_rules of its END map file, end_map::MapSlotRow and
    // end_map::MapRuleRow; none for an EA map), read when the map is read and kept in MapCache.ini
    // (end_map::SlotRulesCacheText), so the lobbies and the game start know them without opening the map. A map
    // without them plays as always.
    std::vector<end_map::MapSlotRow> mapSlots;
    std::vector<end_map::MapRuleRow> mapRules;
};

// TheSuperHackers @performance xezon 02/11/2025 Simplifies and improves the implementation of MapCache
// to prevent expensive reoccurring redundant map cache reads.

class MapCache : public std::map<AsciiString, MapMetaData> {
    using MapNameSet = std::set<AsciiString>;

  public:
    // How many END identities this cache computed and took from the ones kept between runs (MapIdentityCheck): what
    // -listMapsIdentitySearch prints (Common/MapListReport.h).
    struct EndIdentityCounts {
        std::size_t computed = 0;
        std::size_t stored = 0;
    };

    MapCache();
    // Keeps the END identities computed since they were last kept (MapIdentityStore).
    ~MapCache();

    void updateCache();

    AsciiString getMapDir() const;
    AsciiString getUserMapDir() const;
    AsciiString getMapExtension() const;

    const MapMetaData* findMap(AsciiString mapName);

    // Reads one map file outside the map folders into the cache (the map a replay carries, RecorderClass): the map
    // the game is played on, which no map list shows. Nothing when it is not a map the game can read.
    const MapMetaData* addMapFile(const AsciiString& fileName);

    // The map whose identity is crc and size, for a replay or game
    // whose map path is not in the cache: first an EA map with that legacy identity (retail and older
    // replays carry it), then any map with that END identity. A map whose CRC matches is taken when
    // none matches both. Nothing when none matches.
    const MapMetaData* findMapByIdentity(UnsignedInt crc, UnsignedInt size);

    const EndIdentityCounts& getEndIdentityCounts() const;

    // Whether a map path names an END map file (.endmap).
    static Bool isEndMapPath(const AsciiString& mapPath);

    // The map dialog's tab that lists this map (GameClient/MapListTabs.h); nothing for
    // a map the cache does not know.
    std::optional<MapListTab> findMapTab(const AsciiString& mapName);

    // allow us to create a set of shippable maps to be in mapcache.ini.  For use with -buildMapCache.
    // The map files the last read of each folder found and left out, with the reason
    // (wrong folder, not a map the game can read): what the map lists (GameClient/MapCatalog.h) report as rejected.
    const std::vector<MapCatalogRejection>& rejectedFiles() const {
        return rejectedFileList;
    }

    // The maps of a newer END the last read of each folder found (MapMetaData::needsNewerEnd),
    // by their lower case path: what the map lists show as not playable.
    const std::map<AsciiString, MapMetaData>& newerEndMaps() const;
    // The map of a newer END at that path; nothing when the map is not one.
    const MapMetaData* findMapOfNewerEnd(AsciiString mapName) const;

    // FALSE: updateCache writes no MapCache.ini. -listMaps (Common/MapListReport.h)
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
    // Drops the rejected files of a folder before it is read again.
    void forgetRejectedFiles(const AsciiString& mapDir);
    void prepareUnseenMaps(const AsciiString& mapDir);
    Bool clearUnseenMaps(const AsciiString& mapDir);
    void loadMapsFromMapCacheINI(const AsciiString& mapDir);
    Bool loadMapsFromDisk(const AsciiString& mapDir,
                          Bool isOfficial,
                          Bool filterByAllowedMaps = FALSE);  // returns true if we needed to (re)parse a map
    // END's official maps: the END map files (<mapDir>\<name>\<name>.endmap) of the
    // archives END brings (EndMaps.big, BIGFileSystem::loadEndArchives), listed among the official maps like EA's, which
    // come from the archives' MapCache.ini. Read again at each update (a map already in the cache is not reloaded).
    void loadEndMapsFromArchives(const AsciiString& mapDir);
    Bool addMap(const AsciiString& mapDir,
                const AsciiString& fname,
                const AsciiString& lowerFname,
                FileInfo& fileInfo,
                Bool isOfficial);  ///< returns true if it had to (re)parse the map
    // Keeps a map file of a newer END (newerEndMaps); FALSE for any other file.
    Bool addMapOfNewerEnd(const AsciiString& fileName, const AsciiString& lowerFileName, Bool isOfficial);
    void writeCacheINI(const AsciiString& mapDir);
    // The map's texts from its name label (m_nameLookupTag) and its own strings:
    // m_displayName, title, description, author.
    void readMapTexts(MapMetaData& mapMetaData, const AsciiString& fname, const AsciiString& lowerFname) const;
    void computeEndIdentity(MapMetaData& mapMetaData);
    // findMapByIdentity without keeping the identities it computed.
    const MapMetaData* findMapByIdentityAmongMaps(UnsignedInt crc, UnsignedInt size);
    // The identity kept from an earlier run for that map; nothing when none is (MapIdentityStore, loaded the first time).
    const MapIdentityRecord* storedIdentity(const AsciiString& mapPath);
    // Keeps the identity just computed for the map (with storedIdentitiesChanged).
    void rememberIdentity(const MapMetaData& mapMetaData);
    // Writes the kept identities of the maps in the cache when any changed since they were last written.
    void saveStoredIdentities();
    // The slot rules and map rules of an END map file (mapSlots, mapRules); an EA map has none.
    void readSlotRules(MapMetaData& mapMetaData, const AsciiString& fileName, const AsciiString& lowerFileName) const;

    static const char* const mapCacheName;

    MapNameSet m_allowedMaps;
    Bool m_doCreateStandardMapCacheINI;
    Bool m_doLoadStandardMapCacheINI;
    Bool m_doLoadUserMapCacheINI;
    std::vector<MapCatalogRejection> rejectedFileList;
    // The maps of a newer END (newerEndMaps).
    std::map<AsciiString, MapMetaData> mapsOfNewerEnd;
    Bool writesCacheFiles = TRUE;
    // The stamps of the files of a map's END identity (computeEndIdentity).
    MapFileStampsImpl mapFileStamps;
    MapIdentitySources mapIdentitySources{this->mapFileStamps};
    MapIdentityCheck mapIdentityCheck{this->mapIdentitySources};
    EndIdentityCounts endIdentityCounts;
    // The END identities between runs of the game (storedIdentity): made, and the file read, the first time one is
    // asked for.
    std::unique_ptr<MapIdentityStore> mapIdentityStore;
    MapIdentityText::Records storedIdentities;
    bool storedIdentitiesChanged = false;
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
// The maps of one tab of the map dialog (GameClient/MapListTabs.h): END's own maps,
// EA's official maps without END's, or the user data folder's maps. Return the selected index.
Int populateMapListbox(GameWindow* listbox,
                       MapListTab tab,
                       Bool isMultiplayer,
                       AsciiString mapToSelect = AsciiString::TheEmptyString);
Int populateMapListboxNoReset(GameWindow* listbox,
                              MapListTab tab,
                              Bool isMultiplayer,
                              AsciiString mapToSelect = AsciiString::TheEmptyString);
// The Skirmish map dialog's list of a tab (MapCatalog::skirmishList). Return the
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
