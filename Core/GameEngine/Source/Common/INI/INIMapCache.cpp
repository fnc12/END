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

// FILE: INIMapCache.cpp ///////////////////////////////////////////////////////////////////////////
// Author: Matthew D. Campbell, February 2002
// Desc:   Parsing MapCache INI entries
///////////////////////////////////////////////////////////////////////////////////////////////////

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/INI.h"
#include "GameClient/MapUtil.h"
#include "GameClient/GameText.h"
#include "GameNetwork/NetworkDefs.h"
#include "Common/NameKeyGenerator.h"
#include "Common/WellKnownKeys.h"
#include "Common/QuotedPrintable.h"
#include "end_map/slot_rules_cache_text.h"

#include <optional>
#include <string>
#include <vector>

// Support both POSIX and Windows separators when deriving map display names.
static const char* findLastPathSeparator(const AsciiString& path) {
    const char* backslash = path.reverseFind('\\');
    const char* slash = path.reverseFind('/');

    if (!backslash) {
        return slash;
    }

    if (!slash) {
        return backslash;
    }

    return slash > backslash ? slash : backslash;
}

class MapMetaDataReader {
  public:
    Region3D m_extent;
    Int m_numPlayers;
    Bool m_isMultiplayer;
    AsciiString m_asciiDisplayName;
    AsciiString m_asciiNameLookupTag;

    Bool m_isOfficial;
    WinTimeStamp m_timestamp;
    UnsignedInt m_filesize;
    UnsignedInt m_CRC;

    Coord3D m_waypoints[MAX_SLOTS];
    Coord3D m_initialCameraPosition;
    Coord3DList m_supplyPositions;
    Coord3DList m_techPositions;
    // The slot rules and map rules of an END map (end_map::SlotRulesCacheText). slotRulesRead: the entry says they
    // were read; unreadableSlotRules: a line of them this build cannot read.
    std::vector<end_map::MapSlotRow> mapSlots;
    std::vector<end_map::MapRuleRow> mapRules;
    Bool slotRulesRead = FALSE;
    Bool unreadableSlotRules = FALSE;
    static const FieldParse m_mapFieldParseTable[];  ///< the parse table for INI definition
    const FieldParse* getFieldParse() const {
        return m_mapFieldParseTable;
    }

    static void parseSupplyPositionCoord3D(INI* ini, void* instance, void* /*store*/, const void* /*userData*/);
    static void parseTechPositionsCoord3D(INI* ini, void* instance, void* /*store*/, const void* /*userData*/);
    static void parseMapSlot(INI* ini, void* instance, void* /*store*/, const void* /*userData*/);
    static void parseMapRule(INI* ini, void* instance, void* /*store*/, const void* /*userData*/);

  private:
    // The rest of the field's line: its tokens joined by one space.
    static std::string fieldValue(INI* ini);
};

std::string MapMetaDataReader::fieldValue(INI* ini) {
    std::string value;
    for (const char* token = ini->getNextTokenOrNull(); token != nullptr; token = ini->getNextTokenOrNull()) {
        if (!value.empty()) {
            value += ' ';
        }
        value += token;
    }
    return value;
}

void MapMetaDataReader::parseMapSlot(INI* ini, void* instance, void* /*store*/, const void* /*userData*/) {
    MapMetaDataReader& mapMetaDataReader = *static_cast<MapMetaDataReader*>(instance);
    const end_map::SlotRulesCacheText slotRulesCacheText;
    if (std::optional<end_map::MapSlotRow> mapSlotRow = slotRulesCacheText.readSlot(fieldValue(ini))) {
        mapMetaDataReader.mapSlots.push_back(std::move(*mapSlotRow));
    } else {
        mapMetaDataReader.unreadableSlotRules = TRUE;
    }
}

void MapMetaDataReader::parseMapRule(INI* ini, void* instance, void* /*store*/, const void* /*userData*/) {
    MapMetaDataReader& mapMetaDataReader = *static_cast<MapMetaDataReader*>(instance);
    const end_map::SlotRulesCacheText slotRulesCacheText;
    if (std::optional<end_map::MapRuleRow> mapRuleRow = slotRulesCacheText.readRule(fieldValue(ini))) {
        mapMetaDataReader.mapRules.push_back(std::move(*mapRuleRow));
    } else {
        mapMetaDataReader.unreadableSlotRules = TRUE;
    }
}

void MapMetaDataReader::parseSupplyPositionCoord3D(INI* ini,
                                                   void* instance,
                                                   void* /*store*/,
                                                   const void* /*userData*/) {
    MapMetaDataReader& mapMetaDataReader = *static_cast<MapMetaDataReader*>(instance);
    Coord3D coord3d;
    INI::parseCoord3D(ini, nullptr, &coord3d, nullptr);
    mapMetaDataReader.m_supplyPositions.push_front(coord3d);
}

void MapMetaDataReader::parseTechPositionsCoord3D(INI* ini, void* instance, void* /*store*/, const void* /*userData*/) {
    MapMetaDataReader& mapMetaDataReader = *static_cast<MapMetaDataReader*>(instance);
    Coord3D coord3d;
    INI::parseCoord3D(ini, nullptr, &coord3d, nullptr);
    mapMetaDataReader.m_techPositions.push_front(coord3d);
}

const FieldParse MapMetaDataReader::m_mapFieldParseTable[] = {

    {"isOfficial", INI::parseBool, nullptr, offsetof(MapMetaDataReader, m_isOfficial)},
    {"isMultiplayer", INI::parseBool, nullptr, offsetof(MapMetaDataReader, m_isMultiplayer)},
    {"extentMin", INI::parseCoord3D, nullptr, offsetof(MapMetaDataReader, m_extent.lo)},
    {"extentMax", INI::parseCoord3D, nullptr, offsetof(MapMetaDataReader, m_extent.hi)},
    {"numPlayers", INI::parseInt, nullptr, offsetof(MapMetaDataReader, m_numPlayers)},
    {"fileSize", INI::parseUnsignedInt, nullptr, offsetof(MapMetaDataReader, m_filesize)},
    {"fileCRC", INI::parseUnsignedInt, nullptr, offsetof(MapMetaDataReader, m_CRC)},
    {"timestampLo", INI::parseInt, nullptr, offsetof(MapMetaDataReader, m_timestamp.m_lowTimeStamp)},
    {"timestampHi", INI::parseInt, nullptr, offsetof(MapMetaDataReader, m_timestamp.m_highTimeStamp)},
    {"displayName", INI::parseAsciiString, nullptr, offsetof(MapMetaDataReader, m_asciiDisplayName)},
    {"nameLookupTag", INI::parseAsciiString, nullptr, offsetof(MapMetaDataReader, m_asciiNameLookupTag)},

    {"supplyPosition", parseSupplyPositionCoord3D, nullptr, 0},
    {"techPosition", parseTechPositionsCoord3D, nullptr, 0},

    {"Player_1_Start", INI::parseCoord3D, nullptr, offsetof(MapMetaDataReader, m_waypoints)},
    {"Player_2_Start", INI::parseCoord3D, nullptr, offsetof(MapMetaDataReader, m_waypoints) + sizeof(Coord3D) * 1},
    {"Player_3_Start", INI::parseCoord3D, nullptr, offsetof(MapMetaDataReader, m_waypoints) + sizeof(Coord3D) * 2},
    {"Player_4_Start", INI::parseCoord3D, nullptr, offsetof(MapMetaDataReader, m_waypoints) + sizeof(Coord3D) * 3},
    {"Player_5_Start", INI::parseCoord3D, nullptr, offsetof(MapMetaDataReader, m_waypoints) + sizeof(Coord3D) * 4},
    {"Player_6_Start", INI::parseCoord3D, nullptr, offsetof(MapMetaDataReader, m_waypoints) + sizeof(Coord3D) * 5},
    {"Player_7_Start", INI::parseCoord3D, nullptr, offsetof(MapMetaDataReader, m_waypoints) + sizeof(Coord3D) * 6},
    {"Player_8_Start", INI::parseCoord3D, nullptr, offsetof(MapMetaDataReader, m_waypoints) + sizeof(Coord3D) * 7},

    {"InitialCameraPosition", INI::parseCoord3D, nullptr, offsetof(MapMetaDataReader, m_initialCameraPosition)},

    {end_map::SlotRulesCacheText::slotKey.data(), MapMetaDataReader::parseMapSlot, nullptr, 0},
    {end_map::SlotRulesCacheText::ruleKey.data(), MapMetaDataReader::parseMapRule, nullptr, 0},
    {end_map::SlotRulesCacheText::readKey.data(), INI::parseBool, nullptr, offsetof(MapMetaDataReader, slotRulesRead)},

    {nullptr, nullptr, nullptr, 0}

};

void INI::parseMapCacheDefinition(INI* ini) {
    AsciiString name;
    MapMetaDataReader mdr;
    MapMetaData md;

    // read the name
    const char* c = ini->getNextToken(" \n\r\t");
    name.set(c);
    name = QuotedPrintableToAsciiString(name);
    md.m_waypoints.clear();

    ini->initFromINI(&mdr, mdr.getFieldParse());

    md.m_extent = mdr.m_extent;
    md.m_isOfficial = mdr.m_isOfficial != 0;
    md.m_doesExist = TRUE;
    md.m_isMultiplayer = mdr.m_isMultiplayer != 0;
    md.m_numPlayers = mdr.m_numPlayers;
    // fileSize and fileCRC are the map file's own (its legacy
    // identity); the END identity is computed when the map is looked up (MapCache::findMap).
    md.legacySize = mdr.m_filesize;
    md.legacyCRC = mdr.m_CRC;
    md.m_filesize = 0;
    md.m_CRC = 0;
    md.m_timestamp = mdr.m_timestamp;
    md.mapSlots = std::move(mdr.mapSlots);
    md.mapRules = std::move(mdr.mapRules);
    // An END map whose entry does not hold its slot rules (written by a build before them) or holds a line of them
    // this build cannot read: no CRC, so MapCache::addMap reads the map again and the entry is written anew.
    if (MapCache::isEndMapPath(name) && (!mdr.slotRulesRead || mdr.unreadableSlotRules)) {
        md.legacyCRC = 0;
    }

    md.m_waypoints[TheNameKeyGenerator->keyToName(TheKey_InitialCameraPosition)] = mdr.m_initialCameraPosition;

#if RTS_GENERALS
    md.m_displayName = QuotedPrintableToUnicodeString(mdr.m_asciiDisplayName);
#else
    md.m_nameLookupTag = QuotedPrintableToAsciiString(mdr.m_asciiNameLookupTag);

    // The name without " (n)" is the map's title too (MapMetaData::title, what the map
    // dialog shows under the preview); the two copies of the " (n)" code merged.
    if (md.m_nameLookupTag.isEmpty()) {
        // maps without localized name tags
        AsciiString tempdisplayname;
        tempdisplayname = getFileName(name.str());
        md.title.translate(tempdisplayname);
    } else {
        // official maps with name tags
        md.title = TheGameText->fetch(md.m_nameLookupTag);
    }
    md.m_displayName = md.title;
    if (md.m_numPlayers >= 2) {
        UnicodeString extension;
        extension.format(L" (%d)", md.m_numPlayers);
        md.m_displayName.concat(extension);
    }
#endif

    AsciiString startingCamName;
    for (Int i = 0; i < md.m_numPlayers; ++i) {
        startingCamName.format("Player_%d_Start", i + 1);  // start pos waypoints are 1-based
        md.m_waypoints[startingCamName] = mdr.m_waypoints[i];
    }

    Coord3DList::iterator it = mdr.m_supplyPositions.begin();
    while (it != mdr.m_supplyPositions.end()) {
        md.m_supplyPositions.push_front(*it);
        it++;
    }

    it = mdr.m_techPositions.begin();
    while (it != mdr.m_techPositions.end()) {
        md.m_techPositions.push_front(*it);
        it++;
    }

    if (TheMapCache && !md.m_displayName.isEmpty()) {
        AsciiString lowerName = name;
        lowerName.toLower();
        md.m_fileName = lowerName;
        //		DEBUG_LOG(("INI::parseMapCacheDefinition - adding %s to map cache", lowerName.str()));
        (*TheMapCache)[lowerName] = md;
    }
}
