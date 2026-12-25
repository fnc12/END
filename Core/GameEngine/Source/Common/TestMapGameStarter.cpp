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

#include "Common/TestMapGameStarter.h"

#include "Common/GlobalData.h"
#include "Common/MessageStream.h"
#include "Common/MultiplayerSettings.h"
#include "Common/PlayerTemplate.h"
#include "Common/RandomValue.h"
#include "Common/TestMapAIDifficulties.h"
#include "Common/TestMapListParser.h"
#include "Common/TestMapSettings.h"
#include "GameClient/MapUtil.h"
#include "GameLogic/GameLogic.h"

#include "end_map/utf8_text.h"

#include <array>
#include <charconv>
#include <cstdlib>
#include <format>
#include <iostream>
#include <string>
#include <vector>

TestMapGameStarter::TestMapGameStarter(const TestMapListParser& testMapListParser,
                                       const TestMapAIDifficulties& testMapAIDifficulties) :
    testMapListParser(testMapListParser), testMapAIDifficulties(testMapAIDifficulties) {}

AsciiString TestMapGameStarter::withSeparator(const AsciiString& path, char separator) const {
    AsciiString result;
    for (const char character: std::string_view(path.str())) {
        result.concat((character == '/' || character == '\\') ? separator : character);
    }
    return result;
}

void TestMapGameStarter::printMapName(const MapMetaData& mapMetaData, std::string_view kind) const {
    std::string name;
    for (Int characterIndex = 0; characterIndex < mapMetaData.m_displayName.getLength(); ++characterIndex) {
        end_map::appendUtf8CodePoint(name, char32_t(mapMetaData.m_displayName.getCharAt(characterIndex) & 0xFFFF));
    }
    // official=: which of the skirmish list's two lists shows the map (END's own
    // maps of EndMaps.big are official, MapCache::loadEndMapsFromArchives).
    std::cerr << std::format("TEST_MAP {} lookup='{}' name='{}' official={}\n",
                             kind,
                             mapMetaData.m_nameLookupTag.str(),
                             name.c_str(),
                             mapMetaData.m_isOfficial ? "yes" : "no");
}

const MapMetaData* TestMapGameStarter::findMap(const AsciiString& name) const {
    if (TheMapCache == nullptr) {
        return nullptr;
    }

    std::array<AsciiString, 3> candidates;
    Int count = 0;
    if (name.find('/') == nullptr && name.find('\\') == nullptr && !name.endsWithNoCase(".map")) {
        // A map name: <user Maps>/<name>/<name>.map
        AsciiString path = TheMapCache->getUserMapDir();
        path.concat(getNativePathSeparator());
        path.concat(name);
        path.concat(getNativePathSeparator());
        path.concat(name);
        path.concat(".map");
        candidates.at(count++) = path;
    } else {
        candidates.at(count++) = name;
        candidates.at(count++) = this->withSeparator(name, '/');
        candidates.at(count++) = this->withSeparator(name, '\\');
    }

    for (Int i = 0; i < count; ++i) {
        AsciiString lower = candidates.at(i);
        lower.toLower();
        MapCache::iterator mapCacheEntry = TheMapCache->find(lower);
        if (mapCacheEntry != TheMapCache->end() && !mapCacheEntry->second.m_isOfficial) {
            this->printMapName(mapCacheEntry->second, "map_list_name");
            TheMapCache->erase(mapCacheEntry);
            TheMapCache->updateCache();
        }
        if (const MapMetaData* mapMetaData = TheMapCache->findMap(candidates.at(i))) {
            return mapMetaData;
        }
    }
    return nullptr;
}

SlotState TestMapGameStarter::aiSlotState(Int difficulty) const {
    switch (difficulty) {
        case 0:
            return SLOT_EASY_AI;
        case 2:
            return SLOT_BRUTAL_AI;
        default:
            return SLOT_MED_AI;
    }
}

std::optional<Int> TestMapGameStarter::teamNumberOf(std::string_view team) const {
    if (team.empty()) {
        return -1;
    }
    Int number = 0;
    const std::from_chars_result result = std::from_chars(team.data(), team.data() + team.size(), number);
    if (result.ec != std::errc() || result.ptr != team.data() + team.size()) {
        return std::nullopt;
    }
    if (number == 0) {
        return -1;
    }
    if (number < 1 || number > MAX_SLOTS / 2) {
        return std::nullopt;
    }
    return number - 1;
}

Int TestMapGameStarter::factionIndex(const AsciiString& name) const {
    if (name.isEmpty() || name.compareNoCase("Random") == 0) {
        return PLAYERTEMPLATE_RANDOM;
    }
    for (Int i = 0; i < ThePlayerTemplateStore->getPlayerTemplateCount(); ++i) {
        const PlayerTemplate* playerTemplate = ThePlayerTemplateStore->getNthPlayerTemplate(i);
        if (playerTemplate && playerTemplate->isPlayableSide() && playerTemplate->getName().compareNoCase(name) == 0) {
            return i;
        }
    }
    std::cerr << std::format("TEST_MAP unknown faction '{}', using a random one. Playable factions:", name.str());
    for (Int i = 0; i < ThePlayerTemplateStore->getPlayerTemplateCount(); ++i) {
        const PlayerTemplate* playerTemplate = ThePlayerTemplateStore->getNthPlayerTemplate(i);
        if (playerTemplate && playerTemplate->isPlayableSide()) {
            std::cerr << std::format(" {}", playerTemplate->getName().str());
        }
    }
    std::cerr << "\n";
    return PLAYERTEMPLATE_RANDOM;
}

void TestMapGameStarter::appendNewGame(Bool toCommandList, GameMode mode) const {
    GameMessage* newGameMessage = toCommandList ? newInstance(GameMessage)(GameMessage::MSG_NEW_GAME)
                                                : TheMessageStream->appendMessage(GameMessage::MSG_NEW_GAME);
    newGameMessage->appendIntegerArgument(mode);
    newGameMessage->appendIntegerArgument(DIFFICULTY_NORMAL);
    newGameMessage->appendIntegerArgument(0);
    if (toCommandList) {
        TheCommandList->appendMessage(newGameMessage);
    }
}

void TestMapGameStarter::startGame(const MapMetaData& mapMetaData,
                                   const TestMapSettings& testMapSettings,
                                   Bool toCommandList) const {
    this->printMapName(mapMetaData, "map_name");

    if (!mapMetaData.m_isMultiplayer) {
        // A mission: the map's own players and scripts, like -file.
        std::cerr << std::format("TEST_MAP start map='{}' mode=single_player\n", mapMetaData.m_fileName.str());
        TheWritableGlobalData->m_pendingFile = mapMetaData.m_fileName;
        InitRandom(testMapSettings.seed);
        this->appendNewGame(toCommandList, GAME_SINGLE_PLAYER);
        return;
    }

    if (TheSkirmishGameInfo == nullptr) {
        TheSkirmishGameInfo = NEW SkirmishGameInfo;
    } else if (TheSkirmishGameInfo->isInGame()) {
        TheSkirmishGameInfo->endGame();
    }
    TheSkirmishGameInfo->init();
    TheSkirmishGameInfo->clearSlotList();
    TheSkirmishGameInfo->reset();
    TheSkirmishGameInfo->setLocalIP(TheSkirmishGameInfo->getSlot(0)->getIP());
    TheSkirmishGameInfo->enterGame();

    const Int positions = mapMetaData.m_numPlayers;
    Int startPosition = testMapSettings.startPosition - 1;
    if (startPosition < 0 || startPosition >= positions) {
        startPosition = -1;
    }
    Int aiCount = testMapSettings.aiCount;
    if (aiCount < 0) {
        aiCount = 0;
    }
    if (aiCount > positions - 1) {
        aiCount = positions - 1;
    }
    if (aiCount > MAX_SLOTS - 1) {
        aiCount = MAX_SLOTS - 1;
    }

    GameSlot local;
    local.setState(SLOT_PLAYER, UnicodeString(L"Player"));
    local.setPlayerTemplate(this->factionIndex(testMapSettings.faction));
    local.setStartPos(startPosition);
    // A color index the game does not have is random. The AI slots stay random: the game gives them
    // colors nobody has taken (populateRandomSideAndColor).
    Int color = testMapSettings.color;
    if (color < 0 || TheMultiplayerSettings == nullptr || color >= TheMultiplayerSettings->getNumColors()) {
        color = -1;
    }
    local.setColor(color);
    // -testMapTeam: the local player's team (the AI slots keep none).
    const std::optional<Int> teamNumber = this->teamNumberOf(testMapSettings.team.str());
    if (!teamNumber.has_value()) {
        std::cerr << std::format("TEST_MAP unknown team {}, using no team (teams 1 to {:d})\n",
                                 testMapSettings.team.str(),
                                 MAX_SLOTS / 2);
    }
    local.setTeamNumber(teamNumber.value_or(-1));
    TheSkirmishGameInfo->setSlot(0, local);
    // Each AI slot's faction, start position and difficulty (-testMapAIFaction, -testMapAIStart,
    // -testMapAIDifficulty).
    const std::vector<std::string> aiFactions = this->testMapListParser.items(testMapSettings.aiFactions.str());
    const std::vector<std::string> aiStarts = this->testMapListParser.items(testMapSettings.aiStarts.str());
    for (Int i = 1; i < MAX_SLOTS; ++i) {
        GameSlot slot;
        if (i <= aiCount) {
            const size_t aiIndex = static_cast<size_t>(i - 1);
            slot.setState(this->aiSlotState(this->testMapAIDifficulties.ofSlot(aiIndex)));
            slot.setPlayerTemplate(aiIndex < aiFactions.size() ? this->factionIndex(aiFactions.at(aiIndex).c_str())
                                                               : PLAYERTEMPLATE_RANDOM);
            Int aiStart = aiIndex < aiStarts.size() ? atoi(aiStarts.at(aiIndex).c_str()) - 1 : -1;
            if (aiStart < 0 || aiStart >= positions) {
                aiStart = -1;
            }
            slot.setStartPos(aiStart);
            slot.setColor(-1);
        } else {
            slot.setState(SLOT_CLOSED);
        }
        TheSkirmishGameInfo->setSlot(i, slot);
    }

    TheSkirmishGameInfo->setMap(mapMetaData.m_fileName);
    TheSkirmishGameInfo->setMapCRC(mapMetaData.m_CRC);
    TheSkirmishGameInfo->setMapSize(mapMetaData.m_filesize);
    TheSkirmishGameInfo->setSeed(testMapSettings.seed != 0 ? testMapSettings.seed : GetTickCount());
    TheSkirmishGameInfo->setSuperweaponRestriction(0);
    TheWritableGlobalData->m_mapName = mapMetaData.m_fileName;
    TheSkirmishGameInfo->startGame(0);

    std::cerr << std::format("TEST_MAP start map='{}' mode=skirmish positions={:d} faction={} start={:d} color={:d} "
                             "ai={:d} difficulty={:d}\n",
                             mapMetaData.m_fileName.str(),
                             positions,
                             testMapSettings.faction.str(),
                             startPosition + 1,
                             color,
                             aiCount,
                             this->testMapAIDifficulties.ofSlot(0));

    InitRandom(TheSkirmishGameInfo->getSeed());
    this->appendNewGame(toCommandList, GAME_SKIRMISH);
}
