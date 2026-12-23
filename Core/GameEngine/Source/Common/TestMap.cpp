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

// -testMap: start a map straight from the command line (see TestMap.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#define DEFINE_DEATH_NAMES

#include "Common/TestMap.h"
#include "Common/TestMapProjectileSighting.h"

#include "Common/AudioEventRTS.h"
#include "Common/BuildAssistant.h"
#include "Common/EndMap.h"
#include "Common/FrameHitchLog.h"
#include "Common/FrameHitchScope.h"
#include "Common/GameAudio.h"
#include "Common/GameEngine.h"
#include "Common/GameState.h"
#include "Common/GlobalData.h"
#include "Common/INIException.h"
#include "Common/MessageStream.h"
#include "Common/MultiplayerSettings.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/PlayerTemplate.h"
#include "Common/Radar.h"
#include "Common/RandomValue.h"
#include "Common/Recorder.h"
#include "Common/SaveLoadFailureReason.h"
#include "Common/SpecialPower.h"
#include "Common/Team.h"
#include "Common/ThingFactory.h"
#include "Common/ThingTemplate.h"
#include "Common/Upgrade.h"
#include "Common/XferCRC.h"
#include "GameClient/CommandXlat.h"
#include "GameClient/ControlBar.h"
#include "GameClient/Display.h"
#include "GameClient/Drawable.h"
#include "Common/DrawModule.h"
#include "GameClient/GameClient.h"
#include "GameClient/GameText.h"
#include "GameClient/Image.h"
#include "GameClient/InGameUI.h"
#include "GameClient/MapUtil.h"
#include "GameClient/TerrainVisual.h"
#include "GameClient/View.h"
#include "GameLogic/AI.h"
#include "GameLogic/AIPathfind.h"
#include "GameLogic/ExperienceTracker.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/PartitionManager.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/BodyModule.h"
#include "GameLogic/Module/ContainModule.h"
#include "GameLogic/Module/PhysicsUpdate.h"
#include "GameLogic/Module/ProductionUpdate.h"
#include "GameLogic/Module/UpdateModule.h"
#include "GameLogic/PolygonTrigger.h"
#include "GameLogic/ScriptEngine.h"
#include "GameLogic/Scripts.h"
#include "GameLogic/SidesList.h"
#include "GameLogic/TerrainLogic.h"
#include "GameLogic/Weapon.h"
#include "GameLogic/WeaponSet.h"
#include "GameNetwork/GameInfo.h"
#if RTS_ZEROHOUR
#include "GameLogic/EndTriggers.h"
#include "GameLogic/LiveDepositTable.h"
#include "GameLogic/Module/DieModule.h"
#include "GameLogic/Module/FXListDie.h"
#include "GameLogic/Module/SwallowModulesRule.h"
#endif

#include "end_map/content_digester.h"
#include "end_map/utf8_text.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <iostream>
#include <map>
#include <string>
#include <typeinfo>
#if !defined(_MSC_VER)
#include <cxxabi.h>
#endif
#include <string_view>
#include <thread>
#include <vector>

TestMap::Settings TestMap::s_settings;
Bool TestMap::s_testPlay = FALSE;
UnsignedInt TestMap::s_ordersFrame = ~0u;
Int TestMap::s_startObjectsLocal = 0;
Int TestMap::s_startObjects = 0;
Int TestMap::s_startObjectsSkipped = 0;
Int TestMap::s_loadedObjects = 0;

void TestMap::noteStartPositionObject(const Team* team) {
    if (team == nullptr) {
        ++s_startObjectsSkipped;
        return;
    }
    ++s_startObjects;
    if (ThePlayerList && team->getControllingPlayer() == ThePlayerList->getLocalPlayer()) {
        ++s_startObjectsLocal;
    }
}

TestMap::Settings::Settings() :
    faction("FactionAmerica"), aiCount(1), aiDifficulty(1), startPosition(1), color(-1), frames(300), seed(0),
    saveFrame(0), realTime(FALSE), crcTraceFrame(0), trackObjectsFrames(0), musicScripts(FALSE), audioLog(FALSE),
    roads(FALSE), swallowModules(FALSE) {}

Bool TestMap::isRequested() {
    return s_settings.map.isNotEmpty();
}

Bool TestMap::isTestPlay() {
    return s_testPlay;
}

namespace {
    AsciiString withSeparator(const AsciiString& path, char separator) {
        AsciiString result;
        for (const char character: std::string_view(path.str())) {
            result.concat((character == '/' || character == '\\') ? separator : character);
        }
        return result;
    }

    // The name the map list shows for the map (MapCache's display
    // name, from its map.str or the game's strings), printed as UTF-8.
    // Which name: "map_name" (the map read now) or "map_list_name" (the
    // skirmish list's entry before the test reads the map again, from MapCache.ini when the map is cached).
    void printMapName(const MapMetaData& mapMetaData, std::string_view kind) {
        std::string name;
        for (Int characterIndex = 0; characterIndex < mapMetaData.m_displayName.getLength(); ++characterIndex) {
            end_map::appendUtf8CodePoint(name, char32_t(mapMetaData.m_displayName.getCharAt(characterIndex) & 0xFFFF));
        }
        // official=: which of the skirmish list's two lists shows the map (END's own
        // maps of EndMaps.big are official, MapCache::loadEndMapsFromArchives).
        fprintf(stderr,
                "TEST_MAP %.*s lookup='%s' name='%s' official=%s\n",
                int(kind.size()),
                kind.data(),
                mapMetaData.m_nameLookupTag.str(),
                name.c_str(),
                mapMetaData.m_isOfficial ? "yes" : "no");
    }

    // The map's cache entry, read again from its file: a map saved over with the same size (an editor
    // that moved a start waypoint) would otherwise keep its old start positions and CRC, because the
    // cache compares only the file size.
    const MapMetaData* findTestMap(const AsciiString& name) {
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
            candidates.at(count++) = withSeparator(name, '/');
            candidates.at(count++) = withSeparator(name, '\\');
        }

        for (Int i = 0; i < count; ++i) {
            AsciiString lower = candidates.at(i);
            lower.toLower();
            MapCache::iterator it = TheMapCache->find(lower);
            if (it != TheMapCache->end() && !it->second.m_isOfficial) {
                printMapName(it->second, "map_list_name");
                TheMapCache->erase(it);
                TheMapCache->updateCache();
            }
            if (const MapMetaData* mapMetaData = TheMapCache->findMap(candidates.at(i))) {
                return mapMetaData;
            }
        }
        return nullptr;
    }

    SlotState aiSlotState(Int difficulty) {
        switch (difficulty) {
            case 0:
                return SLOT_EASY_AI;
            case 2:
                return SLOT_BRUTAL_AI;
            default:
                return SLOT_MED_AI;
        }
    }

    // The playable faction's PlayerTemplate index, PLAYERTEMPLATE_RANDOM for "Random" or an unknown name.
    Int factionIndex(const AsciiString& name) {
        if (name.isEmpty() || name.compareNoCase("Random") == 0) {
            return PLAYERTEMPLATE_RANDOM;
        }
        for (Int i = 0; i < ThePlayerTemplateStore->getPlayerTemplateCount(); ++i) {
            const PlayerTemplate* playerTemplate = ThePlayerTemplateStore->getNthPlayerTemplate(i);
            if (playerTemplate && playerTemplate->isPlayableSide() &&
                playerTemplate->getName().compareNoCase(name) == 0) {
                return i;
            }
        }
        fprintf(stderr, "TEST_MAP unknown faction '%s', using a random one. Playable factions:", name.str());
        for (Int i = 0; i < ThePlayerTemplateStore->getPlayerTemplateCount(); ++i) {
            const PlayerTemplate* pt = ThePlayerTemplateStore->getNthPlayerTemplate(i);
            if (pt && pt->isPlayableSide()) {
                fprintf(stderr, " %s", pt->getName().str());
            }
        }
        fprintf(stderr, "\n");
        fflush(stderr);
        return PLAYERTEMPLATE_RANDOM;
    }

    // A list "a;b;c" of -testMapAIFaction or -testMapAIStart as its items.
    std::vector<std::string> listItems(std::string_view list) {
        std::vector<std::string> items;
        while (!list.empty()) {
            const size_t semicolon = list.find(';');
            items.emplace_back(list.substr(0, semicolon));
            list.remove_prefix(semicolon == std::string_view::npos ? list.size() : semicolon + 1);
        }
        return items;
    }

    void appendNewGame(Bool toCommandList, GameMode mode) {
        GameMessage* msg = toCommandList ? newInstance(GameMessage)(GameMessage::MSG_NEW_GAME)
                                         : TheMessageStream->appendMessage(GameMessage::MSG_NEW_GAME);
        msg->appendIntegerArgument(mode);
        msg->appendIntegerArgument(DIFFICULTY_NORMAL);
        msg->appendIntegerArgument(0);
        if (toCommandList) {
            TheCommandList->appendMessage(msg);
        }
    }
}  // namespace

Bool TestMap::start(Bool toCommandList) {
    const Settings& settings = s_settings;
    const MapMetaData* md = findTestMap(settings.map);
    if (md == nullptr) {
        fprintf(stderr,
                "TEST_MAP error: map '%s' not found (user maps: %s)\n",
                settings.map.str(),
                TheMapCache ? TheMapCache->getUserMapDir().str() : "?");
        fflush(stderr);
        return FALSE;
    }

    if (TheGameLogic->isInGame()) {
        TheGameLogic->clearGameData(FALSE);
    }
    s_startObjectsLocal = s_startObjects = s_startObjectsSkipped = 0;
    s_testPlay = TRUE;

    printMapName(*md, "map_name");

    if (!md->m_isMultiplayer) {
        // A mission: the map's own players and scripts, like -file.
        fprintf(stderr, "TEST_MAP start map='%s' mode=single_player\n", md->m_fileName.str());
        fflush(stderr);
        TheWritableGlobalData->m_pendingFile = md->m_fileName;
        InitRandom(settings.seed);
        appendNewGame(toCommandList, GAME_SINGLE_PLAYER);
        return TRUE;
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

    const Int positions = md->m_numPlayers;
    Int startPosition = settings.startPosition - 1;
    if (startPosition < 0 || startPosition >= positions) {
        startPosition = -1;
    }
    Int aiCount = settings.aiCount;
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
    local.setPlayerTemplate(factionIndex(settings.faction));
    local.setStartPos(startPosition);
    // A color index the game does not have is random. The AI slots stay random: the game gives them
    // colors nobody has taken (populateRandomSideAndColor).
    Int color = settings.color;
    if (color < 0 || TheMultiplayerSettings == nullptr || color >= TheMultiplayerSettings->getNumColors()) {
        color = -1;
    }
    local.setColor(color);
    TheSkirmishGameInfo->setSlot(0, local);
    // Each AI slot's faction and start position (-testMapAIFaction, -testMapAIStart).
    const std::vector<std::string> aiFactions = listItems(settings.aiFactions.str());
    const std::vector<std::string> aiStarts = listItems(settings.aiStarts.str());
    for (Int i = 1; i < MAX_SLOTS; ++i) {
        GameSlot slot;
        if (i <= aiCount) {
            const size_t aiIndex = static_cast<size_t>(i - 1);
            slot.setState(aiSlotState(settings.aiDifficulty));
            slot.setPlayerTemplate(aiIndex < aiFactions.size() ? factionIndex(aiFactions.at(aiIndex).c_str())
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

    TheSkirmishGameInfo->setMap(md->m_fileName);
    TheSkirmishGameInfo->setMapCRC(md->m_CRC);
    TheSkirmishGameInfo->setMapSize(md->m_filesize);
    TheSkirmishGameInfo->setSeed(settings.seed != 0 ? settings.seed : GetTickCount());
    TheSkirmishGameInfo->setSuperweaponRestriction(0);
    TheWritableGlobalData->m_mapName = md->m_fileName;
    TheSkirmishGameInfo->startGame(0);

    fprintf(stderr,
            "TEST_MAP start map='%s' mode=skirmish positions=%d faction=%s start=%d color=%d ai=%d difficulty=%d\n",
            md->m_fileName.str(),
            positions,
            settings.faction.str(),
            startPosition + 1,
            color,
            aiCount,
            settings.aiDifficulty);
    fflush(stderr);

    InitRandom(TheSkirmishGameInfo->getSeed());
    appendNewGame(toCommandList, GAME_SKIRMISH);
    return TRUE;
}

void TestMap::startQueued() {
    if (!isRequested()) {
        return;
    }
    start(FALSE);
    s_settings.map.clear();
}

#if RTS_ZEROHOUR
static void
printIncomeDisplay(const AsciiString& objectType, const UnicodeString& text, Int income, void* /*userData*/) {
    AsciiString label;
    label.translate(text);
    fprintf(stderr,
            "TEST_MAP oil_income_display type='%s' text='%s' income=%d\n",
            objectType.str(),
            label.str(),
            income);
}
#endif

// -headless: the state a test map's scripts and map.ini can be
// checked by, printed before the result line: each player's money (and the money its score counts
// as earned), the ColorTint of the drawables (one line per tinted object type) and, in Zero Hour,
// the oil derrick income displays.
static void printHeadlessDetails() {
    for (Int i = 0; ThePlayerList && i < ThePlayerList->getPlayerCount(); ++i) {
        Player* player = ThePlayerList->getNthPlayer(i);
        fprintf(stderr,
                "TEST_MAP player index=%d name='%s' money=%u earned=%d\n",
                i,
                TheNameKeyGenerator->keyToName(player->getPlayerNameKey()).str(),
                player->getMoney()->countMoney(),
                player->getScoreKeeper()->getTotalMoneyEarned());
    }

    // By object type: the number of drawables and the tint (the drawables' template's).
    std::map<AsciiString, std::pair<Int, RGBColor>> tintedDrawables;
    for (Drawable* draw = TheGameClient->firstDrawable(); draw; draw = draw->getNextDrawable()) {
        if (const RGBColor* tint = draw->getTemplate()->getColorTint()) {
            std::pair<Int, RGBColor>& entry = tintedDrawables[draw->getTemplate()->getName()];
            ++entry.first;
            entry.second = *tint;
        }
    }
    for (const auto& [objectType, drawables]: tintedDrawables) {
        fprintf(stderr,
                "TEST_MAP color_tint object=%s drawables=%d R=%.3f G=%.3f B=%.3f\n",
                objectType.str(),
                drawables.first,
                drawables.second.red,
                drawables.second.green,
                drawables.second.blue);
    }

#if RTS_ZEROHOUR
    TheInGameUI->forEachIncomeDisplay(printIncomeDisplay, nullptr);

    // The superweapon countdowns at the top right, each player's: the power, the object,
    // whether the power has a public timer (PublicTimer) and whether the label the line shows (GUI:<power>) is found in the
    // strings. A Ranger given to the computer by a script at frame 0 showed "MISSING: 'GUI:SpecialAbilityRangerCaptureBuilding'".
    for (Int playerIndex = 0; ThePlayerList != nullptr && playerIndex < ThePlayerList->getPlayerCount();
         ++playerIndex) {
        for (const auto& [powerName, superweapons]: TheInGameUI->getSuperweapons(playerIndex)) {
            for (const SuperweaponInfo* superweapon: superweapons) {
                const SpecialPowerTemplate* powerTemplate = superweapon->getSpecialPowerTemplate();
                AsciiString label;
                label.format("GUI:%s", powerName.str());  // as InGameUI draws it
                Bool exists = FALSE;
                TheGameText->fetch(label, &exists);
                fprintf(stderr,
                        "TEST_MAP superweapon_timer player=%d power=%s object=%u public_timer=%s label=%s found=%s\n",
                        playerIndex,
                        powerName.str(),
                        UnsignedInt(superweapon->m_id),
                        powerTemplate->hasPublicTimer() ? "yes" : "no",
                        label.str(),
                        exists ? "yes" : "no");
            }
        }
    }

    // The live deposit table: what each type pays now and its INI amount.
    for (const LiveDepositEntry& liveDepositEntry: TheLiveDepositTable->entries()) {
        fprintf(stderr,
                "TEST_MAP deposit_amount type=%s amount=%d ini=%d\n",
                liveDepositEntry.thingTemplate.get().getName().str(),
                liveDepositEntry.amount,
                liveDepositEntry.iniAmount);
    }
#endif
}

// -testMapObject: what the game made of one template after the
// map's map.ini: found or not, its values, how many there are, and who can build it (command sets
// with a UNIT_BUILD or DOZER_CONSTRUCT button for it, by the templates that use them).
static void printObjectReport(const AsciiString& name) {
    const ThingTemplate* master = TheThingFactory->findTemplate(name, FALSE);
    if (master == nullptr) {
        fprintf(stderr, "TEST_MAP object %s template=no\n", name.str());
        return;
    }
    const ThingTemplate* tmpl = static_cast<const ThingTemplate*>(master->getFinalOverride());
    Int placed = 0;
    for (Object* obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject()) {
        if (obj->getTemplate()->getName() == name) {
            ++placed;
        }
    }
    AsciiString builders;
    if (TheControlBar) {
        for (const ThingTemplate* t = TheThingFactory->firstTemplate(); t; t = t->friend_getNextTemplate()) {
            const ThingTemplate* final = static_cast<const ThingTemplate*>(t->getFinalOverride());
            const CommandSet* set = TheControlBar->findCommandSet(final->friend_getCommandSetString());
            for (Int i = 0; set && i < MAX_COMMANDS_PER_SET; ++i) {
                const CommandButton* button = set->getCommandButton(i);
                if (button &&
                    (button->getCommandType() == GUI_COMMAND_UNIT_BUILD ||
                     button->getCommandType() == GUI_COMMAND_DOZER_CONSTRUCT) &&
                    button->getThingTemplate() && button->getThingTemplate()->getName() == name) {
                    AsciiString entry;
                    entry.format("%s%s:%d", builders.isEmpty() ? "" : ",", t->getName().str(), i + 1);
                    builders.concat(entry);
                }
            }
        }
    }
    const RGBColor* tint = tmpl->getColorTint();
    fprintf(stderr,
            "TEST_MAP object %s template=yes cost=%d scale=%.3f tint=%.3f,%.3f,%.3f placed=%d built_by=%s\n",
            name.str(),
            (Int)tmpl->friend_getBuildCost(),
            tmpl->getAssetScale(),
            tint ? tint->red : 1.0f,
            tint ? tint->green : 1.0f,
            tint ? tint->blue : 1.0f,
            placed,
            builders.isEmpty() ? "-" : builders.str());
}

// -testMapCells: the pathfinder's cell at each point, as the map
// loaded made it (Pathfinder::classifyMapCell: a cliff from the stored bit, water when a corner is under
// water, an obstacle from objects), the ground and water there, and whether a ground or a water
// locomotor may enter it. Read only.
static std::string_view cellTypeName(PathfindCell::CellType cellType) {
    switch (cellType) {
        case PathfindCell::CELL_CLEAR:
            return "clear";
        case PathfindCell::CELL_WATER:
            return "water";
        case PathfindCell::CELL_CLIFF:
            return "cliff";
        case PathfindCell::CELL_RUBBLE:
            return "rubble";
        case PathfindCell::CELL_OBSTACLE:
            return "obstacle";
        case PathfindCell::CELL_BRIDGE_IMPASSABLE:
            return "bridge_impassable";
        case PathfindCell::CELL_IMPASSABLE:
            return "impassable";
    }
    return "unknown";
}

static void printCell(Real x, Real y) {
    Pathfinder* pathfinder = TheAI ? TheAI->pathfinder() : nullptr;
    if (pathfinder == nullptr || TheTerrainLogic == nullptr) {
        fprintf(stderr, "TEST_MAP cell x=%.1f y=%.1f type=none\n", x, y);
        return;
    }
    Coord3D position;
    position.set(x, y, 0.0f);
    ICoord2D cellIndex;
    cellIndex.x = 0;
    cellIndex.y = 0;
    pathfinder->worldToCell(&position, &cellIndex);
    PathfindCell* cell = pathfinder->getCell(LAYER_GROUND, &position);
    Real waterZ = 0.0f;
    Real groundZ = 0.0f;
    const Bool underwater = TheTerrainLogic->isUnderwater(x, y, &waterZ, &groundZ);
    const WaterHandle* waterHandle = TheTerrainLogic->getWaterHandle(x, y);
    std::string_view waterName = "-";
    if (waterHandle != nullptr && waterHandle->m_polygon != nullptr) {
        waterName = waterHandle->m_polygon->getTriggerName().str();
    }
    if (cell == nullptr) {
        fprintf(stderr,
                "TEST_MAP cell x=%.1f y=%.1f type=outside ground_z=%.3f water='%s' water_z=%.3f underwater=%s\n",
                x,
                y,
                groundZ,
                waterName.data(),
                waterZ,
                underwater ? "yes" : "no");
        return;
    }
    const Bool ground = pathfinder->validMovementPosition(FALSE, LOCOMOTORSURFACE_GROUND, cell);
    const Bool water = pathfinder->validMovementPosition(FALSE, LOCOMOTORSURFACE_WATER, cell);
    fprintf(stderr,
            "TEST_MAP cell x=%.1f y=%.1f cell=%d,%d type=%s ground_z=%.3f water='%s' water_z=%.3f underwater=%s"
            " ground_locomotor=%s water_locomotor=%s\n",
            x,
            y,
            cellIndex.x,
            cellIndex.y,
            cellTypeName(cell->getType()).data(),
            groundZ,
            waterName.data(),
            waterZ,
            underwater ? "yes" : "no",
            ground ? "yes" : "no",
            water ? "yes" : "no");
}

// The points of -testMapCells, "x,y;x,y": each one printed; a malformed one is named.
static void printCells(std::string_view points) {
    while (!points.empty()) {
        const size_t semicolon = points.find(';');
        const std::string point(points.substr(0, semicolon));
        points.remove_prefix(semicolon == std::string_view::npos ? points.size() : semicolon + 1);
        if (point.empty()) {
            continue;
        }
        char* end = nullptr;
        const Real x = std::strtof(point.c_str(), &end);
        if (end == point.c_str() || *end != ',') {
            fprintf(stderr, "TEST_MAP error: -testMapCells point '%s' is not x,y\n", point.c_str());
            continue;
        }
        const char* rest = end + 1;
        const Real y = std::strtof(rest, &end);
        if (end == rest || *end != '\0') {
            fprintf(stderr, "TEST_MAP error: -testMapCells point '%s' is not x,y\n", point.c_str());
            continue;
        }
        printCell(x, y);
    }
    fflush(stderr);
}

// -testMapListObjects: whether the object can make a unit now, in the words of
// BuildAssistant::canMakeUnit (what the control bar greys a build button out by, with Player::canBuild's prerequisites).
static std::string_view canMakeName(CanMakeType canMakeType) {
    switch (canMakeType) {
        case CANMAKE_OK:
            return "ok";
        case CANMAKE_NO_PREREQ:
            return "no_prereq";
        case CANMAKE_NO_MONEY:
            return "no_money";
        case CANMAKE_FACTORY_IS_DISABLED:
            return "factory_is_disabled";
        case CANMAKE_QUEUE_FULL:
            return "queue_full";
        case CANMAKE_PARKING_PLACES_FULL:
            return "parking_places_full";
        case CANMAKE_MAXED_OUT_FOR_PLAYER:
            return "maxed_out_for_player";
    }
    return "unknown";
}

// How the local player sees the object (PartitionData's shroud status).
static std::string_view shroudName(const Object& object) {
    const Player* localPlayer = ThePlayerList ? ThePlayerList->getLocalPlayer() : nullptr;
    if (localPlayer == nullptr) {
        return "-";
    }
    switch (object.getShroudedStatus(localPlayer->getPlayerIndex())) {
        case OBJECTSHROUD_CLEAR:
            return "clear";
        case OBJECTSHROUD_PARTIAL_CLEAR:
            return "partial";
        case OBJECTSHROUD_FOGGED:
            return "fogged";
        case OBJECTSHROUD_SHROUDED:
            return "shrouded";
        default:
            return "invalid";
    }
}

// A template's sound for the TEST_MAP lines: the audio event's name ("-" when it has
// none) and whether the game knows that event.
class SoundReport {
  public:
    explicit SoundReport(const AudioEventRTS* audioEvent) {
        if (audioEvent != nullptr) {
            this->eventName = audioEvent->getEventName();
        }
    }

    std::string_view name() const {
        return this->eventName.isEmpty() ? std::string_view("-") : std::string_view(this->eventName.str());
    }

    std::string_view known() const {
        const Bool isKnown = TheAudio != nullptr && this->eventName.isNotEmpty() &&
                             TheAudio->findAudioEventInfo(this->eventName) != nullptr;
        return isKnown ? std::string_view("yes") : std::string_view("no");
    }

  private:
    AsciiString eventName;
};

// The texts the player reads about an object's template, and whether each one was
// found in the game's or the map's strings: "TEST_MAP list_text object=... template=... field=... label=... found=yes|no".
// display_name: the template's DisplayName as the hover tooltip shows it (InGameUI), translated when the INI was read,
// so its label is gone and a missing one shows as "MISSING: '<label>'" (the owner's playtest of 08/12/2026: the
// shipyard's and the ships' tooltips). Each button of its command set: the button's text and tooltip (ControlBar fetches
// them when it shows them), and the name of the upgrade it buys. With followBuilds, the same for each unit a build button
// makes (the shipyard's ships, listed under the shipyard's object id though none is built yet). Read only.
static void printTemplateTexts(UnsignedInt objectId, const ThingTemplate& thingTemplate, Bool followBuilds) {
    const std::string_view missingPrefix = "MISSING:";
    AsciiString displayName;
    displayName.translate(thingTemplate.getDisplayName());
    const Bool displayNameFound = displayName.isNotEmpty() &&
                                  std::string_view(displayName.str()).substr(0, missingPrefix.size()) != missingPrefix;
    fprintf(stderr,
            "TEST_MAP list_text object=%u template=%s field=display_name label=- found=%s\n",
            objectId,
            thingTemplate.getName().str(),
            displayNameFound ? "yes" : "no");
    if (TheControlBar == nullptr || TheGameText == nullptr) {
        return;
    }
    const auto printLabel = [&](const CommandButton& button, std::string_view field, const AsciiString& label) {
        if (label.isEmpty()) {
            return;
        }
        Bool exists = FALSE;
        TheGameText->fetch(label, &exists);
        fprintf(stderr,
                "TEST_MAP list_text object=%u template=%s field=%s:%.*s label=%s found=%s\n",
                objectId,
                thingTemplate.getName().str(),
                button.getName().str(),
                int(field.size()),
                field.data(),
                label.str(),
                exists ? "yes" : "no");
    };
    const CommandSet* commandSet = TheControlBar->findCommandSet(thingTemplate.friend_getCommandSetString());
    for (Int slot = 0; commandSet != nullptr && slot < MAX_COMMANDS_PER_SET; ++slot) {
        const CommandButton* button = commandSet->getCommandButton(slot);
        if (button == nullptr) {
            continue;
        }
        printLabel(*button, "text", button->getTextLabel());
        printLabel(*button, "description", button->getDescriptionLabel());
        if (const UpgradeTemplate* upgrade = button->getUpgradeTemplate()) {
            printLabel(*button, "upgrade", upgrade->getDisplayNameLabel());
        }
        const ThingTemplate* unit = button->getThingTemplate();
        if (followBuilds && button->getCommandType() == GUI_COMMAND_UNIT_BUILD && unit != nullptr) {
            printTemplateTexts(objectId, *unit, FALSE);
        }
    }
}

// One object of -testMapListObjects and its build buttons. Read only.
// contained=: whether the object rides in a transport or sits in a building (its
// position is then its container's), for the test of the computer's invasion by sea.
static void printListedObject(Object& object) {
    const Coord3D& position = *object.getPosition();  // never null
    Real waterZ = 0.0f;
    Real groundZ = 0.0f;
    const Bool overWater =
        TheTerrainLogic != nullptr && TheTerrainLogic->isUnderwater(position.x, position.y, &waterZ, &groundZ);
    Player* player = object.getControllingPlayer();
    AsciiString playerName = "-";
    Int playerIndex = -1;
    if (player != nullptr) {
        playerIndex = player->getPlayerIndex();
        playerName = TheNameKeyGenerator->keyToName(player->getPlayerNameKey());
    }
    // The object's own logic CRC (what the game's CRC adds for it) and its exact state, to find the object and the
    // value that differ when two platforms' logic CRCs do.
    XferCRC xferCRC;
    xferCRC.open("TestMapListObject");
    xferCRC.xferSnapshot(&object);
    xferCRC.close();
    Coord3D velocity;
    velocity.zero();
    if (const PhysicsBehavior* physics = object.getPhysics()) {
        velocity = *physics->getVelocity();
    }
    // radar=: whether the object shows on the radar (minimap) at all, by the rule
    // Radar::addObject applies to its radar priority (headless, the radar itself is a dummy); health=, max_health=: its body's.
    // radius=: its geometry's bounding circle radius, where a weapon's range is measured
    // from (Weapon::isWithinAttackRange, FROM_BOUNDINGSPHERE_2D).
    const BodyModuleInterface* body = object.getBodyModule();
    // team=: the team the object is on (a computer player's script team, e.g. the
    // ship invasion of scripts/qa/maps/shipyard/ai_additions.py, or the player's own team).
    const Team* team = object.getTeam();
    // veterancy=, experience=: its rank (0 regular .. 3 heroic) and experience points
    // (ExperienceTracker), and whether it can gain any (trainable=, IsTrainable); for the owner's playtest of 15/12/2026,
    // where the ships never ranked up.
    const ExperienceTracker* experienceTracker = object.getExperienceTracker();
    fprintf(stderr,
            "TEST_MAP list_object id=%u template=%s name='%s' player=%d player_name='%s' x=%.1f y=%.1f z=%.1f"
            " over_water=%s disabled=%s underpowered=%s contained=%s shroud=%s radar=%s health=%.1f max_health=%.1f "
            "radius=%.3f crc=%08X exact=%.9g,%.9g,%.9g,%.9g velocity=%.9g,%.9g,%.9g"
            " team='%s' veterancy=%d experience=%d trainable=%s\n",
            UnsignedInt(object.getID()),
            object.getTemplate()->getName().str(),
            object.getName().str(),
            playerIndex,
            playerName.str(),
            position.x,
            position.y,
            position.z,
            overWater ? "yes" : "no",
            object.isDisabled() ? "yes" : "no",
            object.isDisabledByType(DISABLED_UNDERPOWERED) ? "yes" : "no",
            object.getContainedBy() != nullptr ? "yes" : "no",
            shroudName(object).data(),
            Radar::isPriorityVisible(object.getRadarPriority()) ? "yes" : "no",
            body != nullptr ? body->getHealth() : 0.0f,
            body != nullptr ? body->getMaxHealth() : 0.0f,
            object.getGeometryInfo().getBoundingCircleRadius(),
            xferCRC.getCRC(),
            position.x,
            position.y,
            position.z,
            object.getOrientation(),
            velocity.x,
            velocity.y,
            velocity.z,
            team != nullptr ? team->getName().str() : "-",
            static_cast<Int>(object.getVeterancyLevel()),
            experienceTracker != nullptr ? experienceTracker->getCurrentExperience() : 0,
            experienceTracker != nullptr && experienceTracker->isTrainable() ? "yes" : "no");
#if RTS_ZEROHOUR
    // Whether its death is announced to its player as "Unit lost"
    // (Object::isAnnouncedAsLostUnit; the owner's playtest of 15/12/2026: the supply drop's planes).
    fprintf(stderr,
            "TEST_MAP lost_unit_announced id=%u template=%s %s\n",
            UnsignedInt(object.getID()),
            object.getTemplate()->getName().str(),
            object.isAnnouncedAsLostUnit() ? "yes" : "no");
#endif
    // For each weapon that fires a projectile: the projectile's template and its
    // scale, and where the shot starts (Weapon::calcProjectileLaunchPosition, the logic's own computation from the
    // model's launch bone, the turrets as they stand), relative to the object: "TEST_MAP launch ...". Read
    // only. For the battleship's shells, which started inside the hull at the waterline (no launch bone).
    for (Int slot = PRIMARY_WEAPON; slot < WEAPONSLOT_COUNT; ++slot) {
        const WeaponSlotType weaponSlot = static_cast<WeaponSlotType>(slot);
        const Weapon* weapon = object.getWeaponInWeaponSlot(weaponSlot);
        if (weapon == nullptr || weapon->getTemplate()->getProjectileTemplate() == nullptr) {
            continue;
        }
        const ThingTemplate& projectile = *weapon->getTemplate()->getProjectileTemplate();
        // One line per barrel (barrel= of barrels=, the model's numbered launch
        // bones that Weapon::privateFireWeapon steps through), for the battleship's volley of a missile per barrel.
        const Drawable* drawable = object.getDrawable();
        const Int barrels = std::max(1, drawable != nullptr ? drawable->getBarrelCount(weaponSlot) : 0);
        for (Int barrel = 0; barrel < barrels; ++barrel) {
            Matrix3D launchTransform(true);
            Coord3D launchPosition;
            Weapon::calcProjectileLaunchPosition(&object, weaponSlot, barrel, launchTransform, launchPosition);
            fprintf(stderr,
                    "TEST_MAP launch object=%u template=%s slot=%d weapon=%s projectile=%s projectile_scale=%.3f"
                    " barrel=%d barrels=%d offset=%.1f,%.1f,%.1f\n",
                    UnsignedInt(object.getID()),
                    object.getTemplate()->getName().str(),
                    slot + 1,
                    weapon->getName().str(),
                    projectile.getName().str(),
                    projectile.getAssetScale(),
                    barrel + 1,
                    barrels,
                    launchPosition.x - position.x,
                    launchPosition.y - position.y,
                    launchPosition.z - position.z);
        }
    }
    // The production queue as the control bar shows it: each entry's unit or upgrade, its
    // price and build time for the owner and its picture (ControlBar::populateBuildQueue shows its button image).
    // The template's draw scale (the size it is drawn at, times its models' bounds),
    // its sight and shroud clearing range, and its select, enter and exit sounds: each audio event's name and whether the
    // game knows that event (AudioManager's events).
    {
        const ThingTemplate& thingTemplate = *object.getTemplate();
        const SoundReport voiceSelect(thingTemplate.getVoiceSelect());
        const SoundReport soundEnter(thingTemplate.getSoundEnter());
        const SoundReport soundExit(thingTemplate.getSoundExit());
        // house_color=: each Draw module, by its tag, and whether its models take the
        // owner's colour when the owner is set or changes (W3DModelDraw's OkToChangeModelColor), "tag:yes,tag:no".
        AsciiString houseColor;
        const ModuleInfo& drawModuleInfo = thingTemplate.getDrawModuleInfo();
        for (Int index = 0; index < drawModuleInfo.getCount(); ++index) {
            const ModuleData* moduleData = drawModuleInfo.getNthData(index);
            if (houseColor.isNotEmpty()) {
                houseColor.concat(',');
            }
            houseColor.concat(drawModuleInfo.getNthTag(index).str());
            houseColor.concat(moduleData != nullptr && moduleData->isOkToChangeModelColor() ? ":yes" : ":no");
        }
        // weapons=: the object's weapon in each slot (slot:name:range, "-" for none).
        // range: the weapon's AttackRange as its template has it, without bonuses (owner, 07/12/2026: the battleship's
        // range is 1.5 times the Tomahawk's; the check reads both from the game).
        AsciiString weapons;
        for (Int slot = PRIMARY_WEAPON; slot < WEAPONSLOT_COUNT; ++slot) {
            const Weapon* weapon = object.getWeaponInWeaponSlot(static_cast<WeaponSlotType>(slot));
            if (weapon == nullptr) {
                continue;
            }
            if (weapons.isNotEmpty()) {
                weapons.concat(',');
            }
            AsciiString entry;
            entry.format("%d:%s:%.1f",
                         slot + 1,
                         weapon->getName().str(),
                         weapon->getTemplate()->getUnmodifiedAttackRange());
            weapons.concat(entry);
        }
        // button_image=, portrait=: the template's pictures (a ModelCameo's name when
        // drawn from models: TEST_MAP model_cameo lines); draw_models=: each Draw module's model in its normal state,
        // "tag:model,..." (the house colour accessory's module among them).
        AsciiString drawModels;
        for (Int index = 0; index < drawModuleInfo.getCount(); ++index) {
            if (drawModels.isNotEmpty()) {
                drawModels.concat(',');
            }
            drawModels.concat(drawModuleInfo.getNthTag(index).str());
            drawModels.concat(':');
            const ModuleData* moduleData = drawModuleInfo.getNthData(index);
            const AsciiString model =
                moduleData != nullptr ? moduleData->getNormalModelName() : AsciiString::TheEmptyString;
            drawModels.concat(model.isEmpty() ? "-" : model.str());
        }
        const Image* buttonImage = thingTemplate.getButtonImage();
        const Image* portrait = thingTemplate.getSelectedPortraitImage();
        fprintf(stderr,
                "TEST_MAP list_template object=%u template=%s scale=%.3f vision=%.1f shroud_clearing=%.1f"
                " voice_select=%s voice_select_event=%s sound_enter=%s sound_enter_event=%s sound_exit=%s "
                "sound_exit_event=%s"
                " house_color=%s weapons=%s button_image=%s portrait=%s draw_models=%s\n",
                UnsignedInt(object.getID()),
                thingTemplate.getName().str(),
                thingTemplate.getAssetScale(),
                thingTemplate.friend_calcVisionRange(),
                thingTemplate.friend_calcShroudClearingRange(),
                voiceSelect.name().data(),
                voiceSelect.known().data(),
                soundEnter.name().data(),
                soundEnter.known().data(),
                soundExit.name().data(),
                soundExit.known().data(),
                houseColor.isEmpty() ? "-" : houseColor.str(),
                weapons.isEmpty() ? "-" : weapons.str(),
                buttonImage != nullptr ? buttonImage->getName().str() : "none",
                portrait != nullptr ? portrait->getName().str() : "none",
                drawModels.isEmpty() ? "-" : drawModels.str());
    }
    printTemplateTexts(UnsignedInt(object.getID()), *object.getTemplate(), TRUE);
    if (const ProductionUpdateInterface* production = object.getProductionUpdateInterface()) {
        for (const ProductionEntry* entry = production->firstProduction(); entry != nullptr;
             entry = production->nextProduction(entry)) {
            // An upgrade researched here: the queue shows the upgrade's own ButtonImage (ControlBar::populateBuildQueue).
            // The entry's unit and upgrade share one pointer (a union): its production type says which one it holds.
            const UpgradeTemplate* upgradeTemplate =
                entry->getProductionType() == PRODUCTION_UPGRADE ? entry->getProductionUpgrade() : nullptr;
            if (upgradeTemplate != nullptr) {
                const Image* upgradeImage = upgradeTemplate->getButtonImage();
                const std::string upgradeLine = std::format(
                    "TEST_MAP list_production object={} upgrade={} cost={} frames={} image={} percent={:.1f}\n",
                    UnsignedInt(object.getID()),
                    upgradeTemplate->getUpgradeName().str(),
                    upgradeTemplate->calcCostToBuild(player),
                    upgradeTemplate->calcTimeToBuild(player),
                    upgradeImage != nullptr ? upgradeImage->getName().str() : "none",
                    entry->getPercentComplete());
                fputs(upgradeLine.c_str(), stderr);
                continue;
            }
            const ThingTemplate* unit = entry->getProductionObject();
            if (unit == nullptr) {
                continue;
            }
            const Image* image = unit->getButtonImage();
            fprintf(stderr,
                    "TEST_MAP list_production object=%u builds=%s cost=%d frames=%d image=%s percent=%.1f\n",
                    UnsignedInt(object.getID()),
                    unit->getName().str(),
                    unit->calcCostToBuild(player),
                    unit->calcTimeToBuild(player),
                    image != nullptr ? image->getName().str() : "none",
                    entry->getPercentComplete());
        }
    }
    if (TheControlBar == nullptr) {
        return;
    }
    const CommandSet* commandSet = TheControlBar->findCommandSet(object.getCommandSetString());
    for (Int slot = 0; commandSet != nullptr && slot < MAX_COMMANDS_PER_SET; ++slot) {
        const CommandButton* button = commandSet->getCommandButton(slot);
        if (button == nullptr || button->getCommandType() != GUI_COMMAND_UNIT_BUILD) {
            continue;
        }
        const ThingTemplate* unit = button->getThingTemplate();
        if (unit == nullptr) {
            continue;
        }
        const Bool prerequisites = player != nullptr && player->canBuild(unit);
        const CanMakeType canMake = TheBuildAssistant->canMakeUnit(&object, unit);
        // image=: the button's picture (none when the control bar has none to show).
        const Image* buttonImage = button->getButtonImage();
        fprintf(stderr,
                "TEST_MAP list_button object=%u slot=%d button=%s builds=%s prerequisites=%s can_make=%s image=%s\n",
                UnsignedInt(object.getID()),
                slot + 1,
                button->getName().str(),
                unit->getName().str(),
                prerequisites ? "yes" : "no",
                canMakeName(canMake).data(),
                buttonImage != nullptr ? buttonImage->getName().str() : "none");
    }
}

// Every ModelCameo block read (GameClient/ModelCameoCollection.h): its image, models,
// size, how many of its pixels show a model, whether it came from the cache, the cached file, its warnings.
static void printModelCameos() {
    if (TheMappedImageCollection == nullptr) {
        return;
    }
    TheMappedImageCollection->modelCameoCollection().forEach([](const ModelCameo& modelCameo) {
        std::string models;
        for (const end_model::CameoModel& cameoModel: modelCameo.cameoRequest.cameoModels) {
            if (!models.empty()) {
                models += ',';
            }
            models += cameoModel.name;
        }
        const end_model::Image& image = modelCameo.cameoPicture.image;
        // pixels_crc=: FNV-1a of the picture's pixels, to tell pictures apart and a cached one from the one drawn.
        UnsignedInt pixelsCrc = 2166136261u;
        for (const std::uint8_t component: image.rgba) {
            pixelsCrc = (pixelsCrc ^ component) * 16777619u;
        }
        fprintf(stderr,
                "TEST_MAP model_cameo image=%s models=%s size=%ux%u picture=%ux%u model_pixels=%u pixels_crc=%08X "
                "cached=%s warnings=%u cache_file=%s\n",
                modelCameo.imageName.c_str(),
                models.c_str(),
                modelCameo.cameoRequest.width,
                modelCameo.cameoRequest.height,
                image.width,
                image.height,
                unsigned(modelCameo.cameoPicture.modelPixels),
                pixelsCrc,
                modelCameo.fromCache ? "yes" : "no",
                unsigned(modelCameo.cameoPicture.warnings.size()),
                modelCameo.cachePath.empty() ? "-" : modelCameo.cachePath.c_str());
        for (const std::string& warning: modelCameo.cameoPicture.warnings) {
            fprintf(stderr,
                    "TEST_MAP model_cameo_warning image=%s %s\n",
                    modelCameo.imageName.c_str(),
                    warning.c_str());
        }
    });
}

// The templates of -testMapListObjects, "a;b": every object of them, in the game's object order.
// -testMapMusicScripts: the skirmish music scripts as they run
// (SkirmishMusicScripts.h): what each script that follows a finished track does, and each restart condition.
static void printMusicScriptsOf(ScriptList& scriptList) {
    std::vector<Script*> scripts;
    for (Script* script = scriptList.getScript(); script != nullptr; script = script->getNext()) {
        scripts.push_back(script);
    }
    for (ScriptGroup* scriptGroup = scriptList.getScriptGroup(); scriptGroup != nullptr;
         scriptGroup = scriptGroup->getNext()) {
        for (Script* script = scriptGroup->getScript(); script != nullptr; script = script->getNext()) {
            scripts.push_back(script);
        }
    }
    for (Script* script: scripts) {
        Bool setsMusic = FALSE;
        std::string timers;
        for (ScriptAction* action = script->getAction(); action != nullptr; action = action->getNext()) {
            if (action->getActionType() == ScriptAction::MUSIC_SET_TRACK) {
                setsMusic = TRUE;
            } else if (action->getActionType() == ScriptAction::SET_MILLISECOND_TIMER) {
                char text[200];
                snprintf(text,
                         sizeof(text),
                         "%s%s=%.1f",
                         timers.empty() ? "" : ";",
                         action->getParameter(0)->getString().str(),
                         action->getParameter(1)->getReal());
                timers += text;
            }
        }
        if (!setsMusic) {
            continue;
        }
        for (OrCondition* orCondition = script->getOrCondition(); orCondition != nullptr;
             orCondition = orCondition->getNextOrCondition()) {
            Condition* expired = nullptr;
            Condition* counter = nullptr;
            Condition* completed = nullptr;
            for (Condition* condition = orCondition->getFirstAndCondition(); condition != nullptr;
                 condition = condition->getNext()) {
                if (condition->getConditionType() == Condition::TIMER_EXPIRED) {
                    expired = condition;
                } else if (condition->getConditionType() == Condition::COUNTER) {
                    counter = condition;
                } else if (condition->getConditionType() == Condition::MUSIC_TRACK_HAS_COMPLETED) {
                    completed = condition;
                }
            }
            if (completed != nullptr) {
                fprintf(stderr,
                        "TEST_MAP music_after_track script='%s' track='%s' counter='%s' value=%d timers='%s'\n",
                        script->getName().str(),
                        completed->getParameter(0)->getString().str(),
                        counter != nullptr ? counter->getParameter(0)->getString().str() : "",
                        counter != nullptr ? counter->getParameter(2)->getInt() : -1,
                        timers.c_str());
            } else if (expired != nullptr && counter != nullptr) {
                fprintf(stderr,
                        "TEST_MAP music_on_timer script='%s' timer='%s' counter='%s' value=%d\n",
                        script->getName().str(),
                        expired->getParameter(0)->getString().str(),
                        counter->getParameter(0)->getString().str(),
                        counter->getParameter(2)->getInt());
            }
        }
    }
}

static void printMusicScripts() {
    for (Int side = 0; side < TheSidesList->getNumSides(); ++side) {
        if (ScriptList* scriptList = TheSidesList->getSideInfo(side)->getScriptList()) {
            printMusicScriptsOf(*scriptList);
        }
    }
}

static void printListedObjects(std::string_view templateNames) {
    printModelCameos();
    const std::vector<std::string> names = listItems(templateNames);
    for (Object* object = TheGameLogic->getFirstObject(); object; object = object->getNextObject()) {
        const std::string_view templateName = object->getTemplate()->getName().str();
        // "*": every object.
        const Bool all = std::find(names.begin(), names.end(), std::string_view("*")) != names.end();
        if (all || std::find(names.begin(), names.end(), templateName) != names.end()) {
            printListedObject(*object);
            TestMap::printObjectAnimations(*object);
        }
    }
    fflush(stderr);
}

// -testMapCrcTrace: an XferCRC that also prints every value it adds, with the
// snapshot (by its class) and the part of the logic CRC it belongs to. Two platforms' traces of the same frame are
// diffed line by line: the first different line is the field that parts them. Read only, as XferCRC is.
class CrcTraceXfer : public XferCRC {
  public:
    void setSection(std::string_view section) {
        this->section = section;
    }

    void xferSnapshot(Snapshot* snapshot) override {
        if (snapshot == nullptr) {
            return;
        }
        const std::string outer = this->snapshot;
        this->snapshot = className(*snapshot);
        XferCRC::xferSnapshot(snapshot);
        this->snapshot = outer;
    }

  protected:
    void xferImplementation(void* data, Int dataSize) override {
        XferCRC::xferImplementation(data, dataSize);
        std::string bytes;
        const UnsignedByte* byte = static_cast<const UnsignedByte*>(data);
        for (Int index = 0; data != nullptr && index < dataSize && index < 64; ++index) {
            std::array<char, 3> hex;
            snprintf(hex.data(), hex.size(), "%02X", UnsignedInt(byte[index]));
            bytes.append(hex.data());
        }
        fprintf(stderr,
                "TEST_MAP crc_trace n=%u section=%s snapshot=%s size=%d crc=%08X bytes=%s\n",
                this->count++,
                this->section.c_str(),
                this->snapshot.empty() ? "-" : this->snapshot.c_str(),
                dataSize,
                getCRC(),
                bytes.empty() ? "-" : bytes.c_str());
    }

  private:
    // The class of a snapshot by the same name on every compiler ("Object", not "class Object" or "6Object").
    static std::string className(const Snapshot& snapshot) {
        const char* name = typeid(snapshot).name();
#if defined(_MSC_VER)
        std::string_view view(name);
        for (const std::string_view prefix: {std::string_view("class "), std::string_view("struct ")}) {
            if (view.substr(0, prefix.size()) == prefix) {
                view.remove_prefix(prefix.size());
            }
        }
        return std::string(view);
#else
        int status = 0;
        char* demangled = abi::__cxa_demangle(name, nullptr, nullptr, &status);
        std::string result = (status == 0 && demangled != nullptr) ? std::string(demangled) : std::string(name);
        std::free(demangled);
        return result;
#endif
    }

    std::string section = "-";
    std::string snapshot;
    UnsignedInt count = 0;
};

// The parts of the logic CRC in GameLogic::getCRC's order, each into its own XferCRC: what -testMapCrcLog prints
// and -testMapCrcTrace traces.
enum class LogicCrcSection { Objects, Seed, Partition, Players, AI, EndTriggers, Count };

static std::string_view logicCrcSectionName(LogicCrcSection section) {
    switch (section) {
        case LogicCrcSection::Objects:
            return "objects";
        case LogicCrcSection::Seed:
            return "seed";
        case LogicCrcSection::Partition:
            return "partition";
        case LogicCrcSection::Players:
            return "players";
        case LogicCrcSection::AI:
            return "ai";
        case LogicCrcSection::EndTriggers:
            return "end_triggers";
        default:
            return "-";
    }
}

static void xferLogicCrcSection(XferCRC& xferCRC, LogicCrcSection section) {
    switch (section) {
        case LogicCrcSection::Objects:
            for (Object* object = TheGameLogic->getFirstObject(); object; object = object->getNextObject()) {
                xferCRC.xferSnapshot(object);
            }
            break;
        case LogicCrcSection::Seed: {
            UnsignedInt seed = GetGameLogicRandomSeedCRC();
            xferCRC.xferUnsignedInt(&seed);
            break;
        }
        case LogicCrcSection::Partition:
            xferCRC.xferSnapshot(ThePartitionManager);
            break;
        case LogicCrcSection::Players:
            xferCRC.xferSnapshot(ThePlayerList);
            break;
        case LogicCrcSection::AI:
            xferCRC.xferSnapshot(TheAI);
            break;
        case LogicCrcSection::EndTriggers:
#if RTS_ZEROHOUR
            if (TheEndTriggers->isActive()) {
                xferCRC.xferSnapshot(TheEndTriggers);
            }
#endif
            break;
        default:
            break;
    }
}

// -testMapCrcLog <first>-<last>: whether this frame is in the range.
static Bool isCrcLogFrame(UnsignedInt frame) {
    const std::string_view range(TestMap::s_settings.crcLog.str());
    if (range.empty()) {
        return FALSE;
    }
    const size_t dash = range.find('-');
    const UnsignedInt first = UnsignedInt(std::atoi(std::string(range.substr(0, dash)).c_str()));
    const UnsignedInt last =
        dash == std::string_view::npos ? first : UnsignedInt(std::atoi(std::string(range.substr(dash + 1)).c_str()));
    return frame >= first && frame <= last;
}

// After a logic frame: -testMapCrcLog's and -testMapCrcTrace's lines. Read only.
// A frame's -testMapCrcLog lines (one per object) are put together and written to stderr at once: a write a frame, not
// a write a line into the unbuffered stderr (the update-order test's 100000 lines took minutes on a hard disk).
static void printFrameCrc() {
    const UnsignedInt frame = TheGameLogic->getFrame();
    if (isCrcLogFrame(frame)) {
        std::string sections;
        for (Int index = 0; index < Int(LogicCrcSection::Count); ++index) {
            const LogicCrcSection section = LogicCrcSection(index);
            XferCRC xferCRC;
            xferCRC.open("TestMapCrcLog");
            xferLogicCrcSection(xferCRC, section);
            xferCRC.close();
            sections += std::format(" {}={:08X}", logicCrcSectionName(section), xferCRC.getCRC());
        }
        std::string frameLines = std::format("TEST_MAP frame_crc frame={} crc={:08X}{}\n",
                                             frame,
                                             TheGameLogic->getCRC(CRC_RECALC),
                                             sections);
#if RTS_ZEROHOUR
        // The order of the sleepy updates (GameLogic::getUpdateOrderCRC).
        frameLines +=
            std::format("TEST_MAP update_order frame={} crc={:08X}\n", frame, TheGameLogic->getUpdateOrderCRC());
#endif
        for (Object* object = TheGameLogic->getFirstObject(); object; object = object->getNextObject()) {
            XferCRC xferCRC;
            xferCRC.open("TestMapCrcLog");
            xferCRC.xferSnapshot(object);
            xferCRC.close();
            frameLines += std::format("TEST_MAP object_crc frame={} id={} template={} crc={:08X}\n",
                                      frame,
                                      UnsignedInt(object->getID()),
                                      object->getTemplate()->getName().str(),
                                      xferCRC.getCRC());
        }
        fwrite(frameLines.data(), 1, frameLines.size(), stderr);
    }
    if (TestMap::s_settings.crcTraceFrame > 0 && frame == UnsignedInt(TestMap::s_settings.crcTraceFrame)) {
        CrcTraceXfer crcTraceXfer;
        crcTraceXfer.open("TestMapCrcTrace");
        for (Int index = 0; index < Int(LogicCrcSection::Count); ++index) {
            const LogicCrcSection section = LogicCrcSection(index);
            crcTraceXfer.setSection(logicCrcSectionName(section));
            xferLogicCrcSection(crcTraceXfer, section);
        }
        crcTraceXfer.close();
    }
    fflush(stderr);
}

// How the map was read (END-TRIGGERS-DESIGN.md 7.4): as an END
// map file or converted from an EA map, its ini rows, strings and files, and its END and legacy
// identities.
void TestMap::printEndMap() {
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

// -testMapRallyPoint "name,x,y,frame": its parts.
static std::vector<std::string> rallyPointFields() {
    std::vector<std::string> fields;
    std::string field;
    for (const char character: std::string_view(TestMap::s_settings.rallyPoint.str())) {
        if (character == ',') {
            fields.push_back(field);
            field.clear();
        } else {
            field.push_back(character);
        }
    }
    fields.push_back(field);
    return fields;
}

// A list "a,b,c;d,e,f" of -testMapBuild or -testMapLookAt as its orders, each split at its commas.
static std::vector<std::vector<std::string>> orderList(const AsciiString& setting) {
    std::vector<std::vector<std::string>> orders(1);
    orders.back().emplace_back();
    for (const char character: std::string_view(setting.str())) {
        if (character == ';') {
            orders.emplace_back();
            orders.back().emplace_back();
        } else if (character == ',') {
            orders.back().emplace_back();
        } else {
            orders.back().back().push_back(character);
        }
    }
    return orders;
}

static UnsignedInt rallyPointFrame() {
    const std::vector<std::string> fields = rallyPointFields();
    return fields.size() == 4 ? static_cast<UnsignedInt>(atoi(fields.at(3).c_str())) : 0u;
}

Bool TestMap::runFrames(UnsignedInt frames) {
    try {
        // The first updates run the new game message, which loads the map, and its first frame.
        // Each frame passes the message stream on to the command list
        // as GameEngine::update does, so the logic CRC messages reach the recorder and the game's replay
        // (the replay of a -headless test map) has them: replay playback compares them.
        for (Int i = 0; i < 10 && TheGameLogic->getFrame() < 1 && !TheGameEngine->getQuitting(); ++i) {
            TheGameClient->updateHeadless();
            TheMessageStream->propagateMessages();
            TheGameLogic->UPDATE();
        }
        if (!TheGameLogic->isInGame() || TheGameLogic->isInShellGame() || TheGameLogic->getFrame() < 1) {
            fprintf(stderr, "TEST_MAP error: the map did not start\n");
            fflush(stderr);
            return FALSE;
        }
        printEndMap();

        // The objects of the map itself (and the players' starting buildings and units).
        s_loadedObjects = 0;
        for (Object* obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject()) {
            ++s_loadedObjects;
        }
        Bool saved = FALSE;
        Bool rallied = s_settings.rallyPoint.isEmpty();
        // -testMapRealTime: each frame starts at its time of a game at normal speed.
        const std::chrono::steady_clock::duration frameDuration =
            std::chrono::microseconds(1000000 / LOGICFRAMES_PER_SECOND);
        std::chrono::steady_clock::time_point nextFrame = std::chrono::steady_clock::now();
        while (TheGameLogic->getFrame() < frames && !TheGameEngine->getQuitting()) {
            if (s_settings.realTime) {
                std::this_thread::sleep_until(nextFrame);
                nextFrame = std::max(nextFrame + frameDuration, std::chrono::steady_clock::now() - frameDuration);
            }
            if (!rallied && TheGameLogic->getFrame() >= rallyPointFrame()) {
                rallied = TRUE;
                sendRallyPoint();
            }
            updateOrders();
            if (!saved && s_settings.saveFrame > 0 &&
                TheGameLogic->getFrame() >= static_cast<UnsignedInt>(s_settings.saveFrame)) {
                saved = TRUE;
                if (!saveAndLoad()) {
                    return FALSE;
                }
            }
            // A headless frame is a frame of the frame hitch log too
            // (Common/FrameHitchLog.h): the logic's stalls of a test map are found without a window.
            TheFrameHitchLog.beginFrame();
            TheGameClient->updateHeadless();
            {
                FrameHitchScope frameHitchScope(TheFrameHitchLog, "MessageStream");
                TheMessageStream->propagateMessages();
            }
            TheGameLogic->UPDATE();
            TheFrameHitchLog.endFrame(TheGameLogic->getFrame(), TRUE);
            printFrameCrc();
        }
    } catch (const INIException& e) {
        // A malformed map ends the game here as GameEngine::execute
        // ends it in a windowed game (a map.ini, or an END map's trigger rows, END-TRIGGERS-DESIGN.md 10.1).
        fprintf(stderr, "TEST_MAP error: the map load failed: %s\n", e.mFailureMessage ? e.mFailureMessage : "");
        fflush(stderr);
        if (e.mFailureMessage) {
            RELEASE_CRASH((e.mFailureMessage));
        } else {
            RELEASE_CRASH(("Uncaught Exception in GameEngine::update"));
        }
    }
    return TRUE;
}

void TestMap::sendRallyPoint() {
    const std::vector<std::string> fields = rallyPointFields();
    Object* object = fields.size() == 4 && TheScriptEngine
                         ? TheScriptEngine->getUnitNamed(AsciiString(fields.at(0).c_str()))
                         : nullptr;
    if (object == nullptr) {
        fprintf(stderr,
                "TEST_MAP error: -testMapRallyPoint '%s': no such object (name,x,y,frame)\n",
                s_settings.rallyPoint.str());
        fflush(stderr);
        return;
    }
    Coord3D destination;
    destination.x = static_cast<Real>(atof(fields.at(1).c_str()));
    destination.y = static_cast<Real>(atof(fields.at(2).c_str()));
    destination.z = TheTerrainLogic ? TheTerrainLogic->getGroundHeight(destination.x, destination.y) : 0.0f;
    GameMessage* message = TheMessageStream->appendMessage(GameMessage::MSG_SET_RALLY_POINT);
    message->appendObjectIDArgument(object->getID());
    message->appendLocationArgument(destination);
}

void TestMap::sendBuildOrders(UnsignedInt frame) {
    for (const std::vector<std::string>& order: orderList(s_settings.build)) {
        if ((order.size() != 3 && order.size() != 5) || static_cast<UnsignedInt>(atoi(order.at(2).c_str())) != frame) {
            continue;
        }
        Object* object = TheScriptEngine ? TheScriptEngine->getUnitNamed(AsciiString(order.at(0).c_str())) : nullptr;
        const CommandButton* button =
            TheControlBar ? TheControlBar->findCommandButton(AsciiString(order.at(1).c_str())) : nullptr;
        const ThingTemplate* unit = button ? button->getThingTemplate() : nullptr;
        // "dozer,button,frame,x,y": a dozer's construct button and where the structure
        // goes, sent as the click on the ground sends it (PlaceEventTranslator: MSG_DOZER_CONSTRUCT).
        if (order.size() == 5) {
            sendConstructionOrder(
                frame,
                object,
                button,
                Coord2D{static_cast<Real>(atof(order.at(3).c_str())), static_cast<Real>(atof(order.at(4).c_str()))});
            continue;
        }
        // "producer,button,frame" of a player upgrade's button: the research queued as its click queues it.
        if (object != nullptr && button != nullptr && button->getCommandType() == GUI_COMMAND_PLAYER_UPGRADE) {
            sendUpgradeOrder(frame, *object, *button);
            continue;
        }
        ProductionUpdateInterface* production = object ? object->getProductionUpdateInterface() : nullptr;
        if (unit == nullptr || production == nullptr) {
            fprintf(stderr,
                    "TEST_MAP error: -testMapBuild '%s,%s': no such producer or build button\n",
                    order.at(0).c_str(),
                    order.at(1).c_str());
            continue;
        }
        // What ControlBar::processCommandUI does for a UNIT_BUILD button of the selected producer.
        const CanMakeType canMake = TheBuildAssistant->canMakeUnit(object, unit);
        fprintf(stderr,
                "TEST_MAP build frame=%u object=%u button=%s builds=%s can_make=%s\n",
                frame,
                UnsignedInt(object->getID()),
                order.at(1).c_str(),
                unit->getName().str(),
                canMakeName(canMake).data());
        if (canMake != CANMAKE_OK) {
            continue;
        }
        if (TheInGameUI != nullptr && object->getDrawable() != nullptr) {
            TheInGameUI->deselectAllDrawables();
            TheInGameUI->selectDrawable(object->getDrawable());
        }
        GameMessage* selection = TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
        selection->appendBooleanArgument(TRUE);
        selection->appendObjectIDArgument(object->getID());
        GameMessage* message = TheMessageStream->appendMessage(GameMessage::MSG_QUEUE_UNIT_CREATE);
        message->appendIntegerArgument(unit->getTemplateID());
        message->appendIntegerArgument(production->requestUniqueUnitID());
    }
    fflush(stderr);
}

void TestMap::sendUpgradeOrder(UnsignedInt frame, Object& producer, const CommandButton& upgradeButton) {
    const UpgradeTemplate* upgradeTemplate = upgradeButton.getUpgradeTemplate();
    ProductionUpdateInterface* production = producer.getProductionUpdateInterface();
    Player* producerPlayer = producer.getControllingPlayer();
    if (upgradeTemplate == nullptr || production == nullptr || producerPlayer == nullptr ||
        TheUpgradeCenter == nullptr) {
        const std::string errorLine =
            std::format("TEST_MAP error: -testMapBuild '{}': no upgrade, producer or player\n",
                        upgradeButton.getName().str());
        fputs(errorLine.c_str(), stderr);
        return;
    }
    // What ControlBar::processCommandUI checks for a PLAYER_UPGRADE button before it sends MSG_QUEUE_UPGRADE.
    const Bool affordable = TheUpgradeCenter->canAffordUpgrade(producerPlayer, upgradeTemplate);
    const CanMakeType canQueue = production->canQueueUpgrade(upgradeTemplate);
    const std::string buildLine =
        std::format("TEST_MAP build frame={} object={} button={} upgrade={} affordable={} can_make={}\n",
                    frame,
                    UnsignedInt(producer.getID()),
                    upgradeButton.getName().str(),
                    upgradeTemplate->getUpgradeName().str(),
                    affordable ? "yes" : "no",
                    canMakeName(canQueue));
    fputs(buildLine.c_str(), stderr);
    if (!affordable || canQueue == CANMAKE_QUEUE_FULL) {
        return;
    }
    if (TheInGameUI != nullptr && producer.getDrawable() != nullptr) {
        TheInGameUI->deselectAllDrawables();
        TheInGameUI->selectDrawable(producer.getDrawable());
    }
    GameMessage* selection = TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
    selection->appendBooleanArgument(TRUE);
    selection->appendObjectIDArgument(producer.getID());
    GameMessage* message = TheMessageStream->appendMessage(GameMessage::MSG_QUEUE_UPGRADE);
    message->appendObjectIDArgument(producer.getID());
    message->appendIntegerArgument(upgradeTemplate->getUpgradeNameKey());
}

void TestMap::sendConstructionOrder(UnsignedInt frame,
                                    Object* dozer,
                                    const CommandButton* button,
                                    const Coord2D& where) {
    const ThingTemplate* structure = button ? button->getThingTemplate() : nullptr;
    if (dozer == nullptr || structure == nullptr || button->getCommandType() != GUI_COMMAND_DOZER_CONSTRUCT) {
        fprintf(stderr, "TEST_MAP error: -testMapBuild: no such dozer or construct button at frame %u\n", frame);
        return;
    }
    const CanMakeType canMake = TheBuildAssistant->canMakeUnit(dozer, structure);
    fprintf(stderr,
            "TEST_MAP build frame=%u object=%u button=%s builds=%s can_make=%s x=%.1f y=%.1f\n",
            frame,
            UnsignedInt(dozer->getID()),
            button->getName().str(),
            structure->getName().str(),
            canMakeName(canMake).data(),
            where.x,
            where.y);
    if (canMake != CANMAKE_OK) {
        return;
    }
    Coord3D location{where.x, where.y, TheTerrainLogic ? TheTerrainLogic->getGroundHeight(where.x, where.y) : 0.0f};
    GameMessage* selection = TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
    selection->appendBooleanArgument(TRUE);
    selection->appendObjectIDArgument(dozer->getID());
    GameMessage* message = TheMessageStream->appendMessage(GameMessage::MSG_DOZER_CONSTRUCT);
    message->appendIntegerArgument(structure->getTemplateID());
    message->appendLocationArgument(location);
    message->appendRealArgument(0.0f);
}

void TestMap::lookAtObjects(UnsignedInt frame) {
    for (const std::vector<std::string>& order: orderList(s_settings.lookAt)) {
        if ((order.size() != 2 && order.size() != 5) || static_cast<UnsignedInt>(atoi(order.at(1).c_str())) != frame) {
            continue;
        }
        const Object* object =
            TheScriptEngine ? TheScriptEngine->getUnitNamed(AsciiString(order.at(0).c_str())) : nullptr;
        if (object == nullptr || TheTacticalView == nullptr) {
            fprintf(stderr, "TEST_MAP error: -testMapLookAt '%s': no such object\n", order.at(0).c_str());
            continue;
        }
        Coord3D position = *object->getPosition();
        Real zoom = 1.0f;
        if (order.size() == 5) {
            position.x += static_cast<Real>(atof(order.at(2).c_str()));
            position.y += static_cast<Real>(atof(order.at(3).c_str()));
            zoom = static_cast<Real>(atof(order.at(4).c_str()));
        }
        TheTacticalView->setZoom(zoom);
        TheTacticalView->lookAt(&position);
        fprintf(stderr,
                "TEST_MAP look_at frame=%u object=%s x=%.1f y=%.1f zoom=%.2f\n",
                frame,
                order.at(0).c_str(),
                position.x,
                position.y,
                zoom);
    }
    fflush(stderr);
}

void TestMap::moveCamera(UnsignedInt frame) {
    for (const std::vector<std::string>& order: orderList(s_settings.cameraAt)) {
        if ((order.size() != 3 && order.size() != 4) || static_cast<UnsignedInt>(atoi(order.at(2).c_str())) != frame) {
            continue;
        }
        if (TheTacticalView == nullptr) {
            fprintf(stderr, "TEST_MAP error: -testMapCameraAt: no tactical view\n");
            continue;
        }
        Coord3D position;
        position.x = static_cast<Real>(atof(order.at(0).c_str()));
        position.y = static_cast<Real>(atof(order.at(1).c_str()));
        position.z = TheTerrainLogic ? TheTerrainLogic->getGroundHeight(position.x, position.y) : 0.0f;
        const Real zoom = order.size() == 4 ? static_cast<Real>(atof(order.at(3).c_str())) : 1.0f;
        TheTacticalView->setZoom(zoom);
        TheTacticalView->lookAt(&position);
        fprintf(stderr, "TEST_MAP camera_at frame=%u x=%.1f y=%.1f zoom=%.2f\n", frame, position.x, position.y, zoom);
    }
    fflush(stderr);
}

void TestMap::printRoads(UnsignedInt frame) {
    static Int printedSegments = -1;
    static Int printedMisplaced = -1;
    Int segments = 0;
    Int misplaced = 0;
    Real farthest = 0.0f;
    if (TheTerrainVisual == nullptr || !TheTerrainVisual->getMisplacedRoadSegments(&segments, &misplaced, &farthest)) {
        return;
    }
    if (segments == printedSegments && misplaced == printedMisplaced) {
        return;
    }
    printedSegments = segments;
    printedMisplaced = misplaced;
    fprintf(stderr,
            "TEST_MAP roads frame=%u segments=%d misplaced=%d farthest=%.0f\n",
            frame,
            segments,
            misplaced,
            farthest);
    fflush(stderr);
}

// What the cursor shows for an attack (WeaponSet's CanAttackResult).
static std::string_view canAttackName(CanAttackResult canAttackResult) {
    switch (canAttackResult) {
        case ATTACKRESULT_NOT_POSSIBLE:
            return "not_possible";
        case ATTACKRESULT_INVALID_SHOT:
            return "invalid_shot";
        case ATTACKRESULT_POSSIBLE_AFTER_MOVING:
            return "possible_after_moving";
        case ATTACKRESULT_POSSIBLE:
            return "possible";
        default:
            return "unknown";
    }
}

// The local player selects the object as a click does.
static void selectForOrder(const Object& object) {
    if (TheInGameUI != nullptr && object.getDrawable() != nullptr) {
        TheInGameUI->deselectAllDrawables();
        TheInGameUI->selectDrawable(object.getDrawable());
    }
    GameMessage* selection = TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
    selection->appendBooleanArgument(TRUE);
    selection->appendObjectIDArgument(object.getID());
}

// The orders are sent even when the cursor would refuse them (what a modified client or a stale message could send), so a
// check can see that the logic refuses them too; can_attack= says what the cursor shows.
void TestMap::sendAttackOrders(UnsignedInt frame) {
    for (const std::vector<std::string>& order: orderList(s_settings.attack)) {
        if ((order.size() != 3 && order.size() != 4) || static_cast<UnsignedInt>(atoi(order.at(2).c_str())) != frame) {
            continue;
        }
        // A fourth field "force": the Ctrl click, a force attack (MSG_DO_FORCE_ATTACK_OBJECT), on a neutral or own object too.
        const Bool forced = order.size() == 4 && order.at(3) == "force";
        Object* object = TheScriptEngine ? TheScriptEngine->getUnitNamed(AsciiString(order.at(0).c_str())) : nullptr;
        Object* target = TheScriptEngine ? TheScriptEngine->getUnitNamed(AsciiString(order.at(1).c_str())) : nullptr;
        if (object == nullptr || target == nullptr) {
            fprintf(stderr,
                    "TEST_MAP error: -testMapAttack '%s,%s': no such object or target\n",
                    order.at(0).c_str(),
                    order.at(1).c_str());
            continue;
        }
        const CanAttackResult canAttack =
            object->getAbleToAttackSpecificObject(forced ? ATTACK_NEW_TARGET_FORCED : ATTACK_NEW_TARGET,
                                                  target,
                                                  CMD_FROM_PLAYER);
        fprintf(stderr,
                "TEST_MAP attack frame=%u object=%u target=%u forced=%s can_attack=%s\n",
                frame,
                UnsignedInt(object->getID()),
                UnsignedInt(target->getID()),
                forced ? "yes" : "no",
                canAttackName(canAttack).data());
        selectForOrder(*object);
        GameMessage* message = TheMessageStream->appendMessage(forced ? GameMessage::MSG_DO_FORCE_ATTACK_OBJECT
                                                                      : GameMessage::MSG_DO_ATTACK_OBJECT);
        message->appendObjectIDArgument(target->getID());
    }
    for (const std::vector<std::string>& order: orderList(s_settings.attackGround)) {
        if (order.size() != 4 || static_cast<UnsignedInt>(atoi(order.at(3).c_str())) != frame) {
            continue;
        }
        Object* object = TheScriptEngine ? TheScriptEngine->getUnitNamed(AsciiString(order.at(0).c_str())) : nullptr;
        if (object == nullptr) {
            fprintf(stderr, "TEST_MAP error: -testMapAttackGround '%s': no such object\n", order.at(0).c_str());
            continue;
        }
        Coord3D position;
        position.x = static_cast<Real>(atof(order.at(1).c_str()));
        position.y = static_cast<Real>(atof(order.at(2).c_str()));
        position.z = TheTerrainLogic ? TheTerrainLogic->getGroundHeight(position.x, position.y) : 0.0f;
        const CanAttackResult canAttack =
            object->getAbleToUseWeaponAgainstTarget(ATTACK_NEW_TARGET, nullptr, &position, CMD_FROM_PLAYER);
        fprintf(stderr,
                "TEST_MAP attack_ground frame=%u object=%u x=%.1f y=%.1f z=%.1f can_attack=%s\n",
                frame,
                UnsignedInt(object->getID()),
                position.x,
                position.y,
                position.z,
                canAttackName(canAttack).data());
        selectForOrder(*object);
        GameMessage* message = TheMessageStream->appendMessage(GameMessage::MSG_DO_FORCE_ATTACK_GROUND);
        message->appendLocationArgument(position);
    }
    fflush(stderr);
}

// Each weapon's last shot frame as seen at the previous logic frame, by object and slot.
// -testMapSelect and -testMapMove: a drag selection and a right click on the ground,
// with the voices the player hears (the owner's playtest of 15/12/2026: two move voices at once).
void TestMap::sendSelectAndMoveOrders(UnsignedInt frame) {
    for (const std::vector<std::string>& order: orderList(s_settings.select)) {
        if (order.size() != 2 || static_cast<UnsignedInt>(atoi(order.at(1).c_str())) != frame) {
            continue;
        }
        TheInGameUI->deselectAllDrawables();
        GameMessage* selection = TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP);
        selection->appendBooleanArgument(TRUE);
        std::vector<std::string> names;
        std::string_view list = order.at(0);
        while (!list.empty()) {
            const size_t plus = list.find('+');
            names.emplace_back(list.substr(0, plus));
            list.remove_prefix(plus == std::string_view::npos ? list.size() : plus + 1);
        }
        for (const std::string& name: names) {
            Object* object = TheScriptEngine ? TheScriptEngine->getUnitNamed(AsciiString(name.c_str())) : nullptr;
            if (object == nullptr || object->getDrawable() == nullptr) {
                fprintf(stderr, "TEST_MAP error: -testMapSelect '%s': no such object\n", name.c_str());
                continue;
            }
            TheInGameUI->selectDrawable(object->getDrawable());
            selection->appendObjectIDArgument(object->getID());
        }
        fprintf(stderr, "TEST_MAP select frame=%u count=%d\n", frame, TheInGameUI->getSelectCount());
    }
    for (const std::vector<std::string>& order: orderList(s_settings.move)) {
        if (order.size() != 3 || static_cast<UnsignedInt>(atoi(order.at(2).c_str())) != frame) {
            continue;
        }
        Coord3D position;
        position.x = static_cast<Real>(atof(order.at(0).c_str()));
        position.y = static_cast<Real>(atof(order.at(1).c_str()));
        position.z = TheTerrainLogic ? TheTerrainLogic->getGroundHeight(position.x, position.y) : 0.0f;
        // As a click on the ground does it (CommandXlat.cpp, MSG_MOUSE_LEFT_CLICK): the context command decides the
        // order, adds its messages to the stream and plays the units' voice.
        TheGameClient->evaluateContextCommand(nullptr, &position, CommandTranslator::DO_COMMAND);
        Int moveMessages = 0;
        for (GameMessage* message = TheMessageStream->getFirstMessage(); message; message = message->next()) {
            if (message->getType() == GameMessage::MSG_DO_MOVETO) {
                ++moveMessages;
            }
        }
        fprintf(stderr,
                "TEST_MAP move frame=%u x=%.1f y=%.1f selected=%d messages=%d\n",
                frame,
                position.x,
                position.y,
                TheInGameUI->getSelectCount(),
                moveMessages);
    }
    fflush(stderr);
}

static std::map<std::pair<UnsignedInt, Int>, UnsignedInt> s_lastShotFrames;

void TestMap::printShots(UnsignedInt frame) {
    const std::vector<std::string> names = listItems(s_settings.shots.str());
    for (Object* object = TheGameLogic->getFirstObject(); object; object = object->getNextObject()) {
        if (std::find(names.begin(), names.end(), std::string(object->getTemplate()->getName().str())) == names.end()) {
            continue;
        }
        for (Int slot = PRIMARY_WEAPON; slot < WEAPONSLOT_COUNT; ++slot) {
            const Weapon* weapon = object->getWeaponInWeaponSlot(static_cast<WeaponSlotType>(slot));
            if (weapon == nullptr) {
                continue;
            }
            const std::pair<UnsignedInt, Int> key(UnsignedInt(object->getID()), slot);
            const UnsignedInt lastShotFrame = weapon->getLastShotFrame();
            const auto seen = s_lastShotFrames.find(key);
            if (seen != s_lastShotFrames.end() && seen->second != lastShotFrame) {
                fprintf(stderr,
                        "TEST_MAP shot frame=%u object=%u template=%s slot=%d weapon=%s\n",
                        lastShotFrame,
                        UnsignedInt(object->getID()),
                        object->getTemplate()->getName().str(),
                        slot + 1,
                        weapon->getName().str());
            }
            s_lastShotFrames[key] = lastShotFrame;
        }
    }
    (void)frame;
    fflush(stderr);
}

// The listed projectiles seen at the previous logic frame, by object id.
static std::map<UnsignedInt, TestMapProjectileSighting> s_projectileSightings;

void TestMap::printProjectiles(UnsignedInt frame) {
    const std::vector<std::string> names = listItems(s_settings.projectiles.str());
    std::map<UnsignedInt, TestMapProjectileSighting> sightings;
    for (Object* object = TheGameLogic->getFirstObject(); object; object = object->getNextObject()) {
        if (std::find(names.begin(), names.end(), std::string(object->getTemplate()->getName().str())) == names.end()) {
            continue;
        }
        TestMapProjectileSighting sighting;
        sighting.frame = frame;
        sighting.templateName = object->getTemplate()->getName().str();
        sighting.launcher = UnsignedInt(object->getProducerID());
        sighting.position = *object->getPosition();
        const AIUpdateInterface* ai = object->getAIUpdateInterface();
        const Object* victim = ai != nullptr ? ai->getCurrentVictim() : nullptr;
        if (victim != nullptr) {
            sighting.victim = UnsignedInt(victim->getID());
            sighting.target = *victim->getPosition();
            sighting.targetRadius = victim->getGeometryInfo().getBoundingCircleRadius();
        } else if (ai != nullptr && ai->getGoalPosition() != nullptr) {
            sighting.target = *ai->getGoalPosition();
        }
        fprintf(stderr,
                "TEST_MAP projectile frame=%u id=%u template=%s launcher=%u x=%.1f y=%.1f z=%.1f victim=%u"
                " target=%.1f,%.1f,%.1f\n",
                frame,
                UnsignedInt(object->getID()),
                sighting.templateName.c_str(),
                sighting.launcher,
                sighting.position.x,
                sighting.position.y,
                sighting.position.z,
                sighting.victim,
                sighting.target.x,
                sighting.target.y,
                sighting.target.z);
        sightings[UnsignedInt(object->getID())] = sighting;
    }
    for (const auto& [id, sighting]: s_projectileSightings) {
        if (sightings.count(id) != 0) {
            continue;
        }
        const Real dx = sighting.position.x - sighting.target.x;
        const Real dy = sighting.position.y - sighting.target.y;
        const Real distance = sqrtf(dx * dx + dy * dy) - sighting.targetRadius;
        fprintf(stderr,
                "TEST_MAP projectile_end frame=%u id=%u template=%s launcher=%u x=%.1f y=%.1f z=%.1f victim=%u"
                " target=%.1f,%.1f,%.1f target_radius=%.1f distance_to_target=%.1f\n",
                sighting.frame,
                id,
                sighting.templateName.c_str(),
                sighting.launcher,
                sighting.position.x,
                sighting.position.y,
                sighting.position.z,
                sighting.victim,
                sighting.target.x,
                sighting.target.y,
                sighting.target.z,
                sighting.targetRadius,
                distance < 0.0f ? 0.0f : distance);
    }
    s_projectileSightings = std::move(sightings);
    fflush(stderr);
}

void TestMap::updateOrders() {
    if (!s_testPlay || TheGameLogic == nullptr || !TheGameLogic->isInGame() || TheGameLogic->isInShellGame()) {
        return;
    }
    const UnsignedInt frame = TheGameLogic->getFrame();
    if (frame == s_ordersFrame) {
        return;
    }
    s_ordersFrame = frame;
    if (s_settings.build.isNotEmpty()) {
        sendBuildOrders(frame);
    }
    if (s_settings.roads) {
        printRoads(frame);
    }
    if (s_settings.lookAt.isNotEmpty()) {
        lookAtObjects(frame);
    }
    if (s_settings.cameraAt.isNotEmpty()) {
        moveCamera(frame);
    }
    if (s_settings.attack.isNotEmpty() || s_settings.attackGround.isNotEmpty()) {
        sendAttackOrders(frame);
    }
    if (s_settings.select.isNotEmpty() || s_settings.move.isNotEmpty()) {
        sendSelectAndMoveOrders(frame);
    }
    if (s_settings.kill.isNotEmpty()) {
        sendKills(frame);
    }
    if (s_settings.shots.isNotEmpty()) {
        printShots(frame);
    }
    if (s_settings.projectiles.isNotEmpty()) {
        printProjectiles(frame);
    }
    if (s_settings.trackObjectsFrames > 0 && s_settings.listObjects.isNotEmpty() &&
        frame % UnsignedInt(s_settings.trackObjectsFrames) == 0) {
        printTrackedObjects(frame);
    }
}

void TestMap::printTrackedObjects(UnsignedInt frame) {
    const std::vector<std::string> names = listItems(s_settings.listObjects.str());
    // "*": every object, as -testMapListObjects takes it (what a death leaves behind, whatever its template).
    const Bool all = std::find(names.begin(), names.end(), std::string_view("*")) != names.end();
    for (Object* object = TheGameLogic->getFirstObject(); object != nullptr; object = object->getNextObject()) {
        if (!all && std::find(names.begin(), names.end(), object->getTemplate()->getName().str()) == names.end()) {
            continue;
        }
        const Coord3D& position = *object->getPosition();
        // z=, ground_z= and water_z= (the terrain's and the water's height there,
        // the water's 0 where there is none): a dying ship sinks under the water, a wreck on land stays on the ground.
        Real waterZ = 0.0f;
        Real groundZ = 0.0f;
        const Bool overWater =
            TheTerrainLogic != nullptr && TheTerrainLogic->isUnderwater(position.x, position.y, &waterZ, &groundZ);
        if (!overWater) {
            waterZ = 0.0f;
            groundZ = TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight(position.x, position.y) : 0.0f;
        }
        const Player* player = object->getControllingPlayer();
        const ContainModuleInterface* contain = object->getContain();
        const Team* team = object->getTeam();
        // model_conditions=: the drawable's model condition flags by name, joined
        // with "+" ("-": none or no drawable), what a script's NAMED_SET_MODEL_CONDITION changed.
        std::string modelConditions;
        if (const Drawable* drawable = object->getDrawable()) {
            const ModelConditionFlags& flags = drawable->getModelConditionFlags();
            for (Int bit = 0; bit < ModelConditionFlags::NumBits; ++bit) {
                if (const char* name = flags.getBitNameIfSet(bit)) {
                    if (!modelConditions.empty()) {
                        modelConditions += '+';
                    }
                    modelConditions += name;
                }
            }
        }
        if (modelConditions.empty()) {
            modelConditions = "-";
        }
        // using_ability=: the object is using a special ability
        // (OBJECT_STATUS_IS_USING_ABILITY: SpecialAbilityUpdate::startPreparation set it, a capture has begun).
        fprintf(stderr,
                "TEST_MAP track_object frame=%u id=%u template=%s player_name='%s' x=%.1f y=%.1f over_water=%s "
                "contained=%s passengers=%u team='%s' z=%.1f ground_z=%.1f water_z=%.1f using_ability=%s "
                "model_conditions=%s\n",
                frame,
                UnsignedInt(object->getID()),
                object->getTemplate()->getName().str(),
                player != nullptr ? TheNameKeyGenerator->keyToName(player->getPlayerNameKey()).str() : "-",
                position.x,
                position.y,
                overWater ? "yes" : "no",
                object->getContainedBy() != nullptr ? "yes" : "no",
                contain != nullptr ? UnsignedInt(contain->getContainCount()) : 0u,
                team != nullptr ? team->getName().str() : "-",
                position.z,
                groundZ,
                waterZ,
                object->testStatus(OBJECT_STATUS_IS_USING_ABILITY) ? "yes" : "no",
                modelConditions.c_str());
    }
    fflush(stderr);
}

void TestMap::printRallyPoint() {
    const std::vector<std::string> fields = rallyPointFields();
    Object* object = fields.size() == 4 && TheScriptEngine
                         ? TheScriptEngine->getUnitNamed(AsciiString(fields.at(0).c_str()))
                         : nullptr;
    ExitInterface* exitInterface = object ? object->getObjectExitInterface() : nullptr;
    const Coord3D* rallyPoint = exitInterface ? exitInterface->getRallyPoint() : nullptr;
    if (rallyPoint == nullptr) {
        fprintf(stderr, "TEST_MAP rally_point object=%s set=no\n", fields.empty() ? "-" : fields.at(0).c_str());
    } else {
        fprintf(stderr,
                "TEST_MAP rally_point object=%s set=yes x=%.1f y=%.1f\n",
                fields.at(0).c_str(),
                rallyPoint->x,
                rallyPoint->y);
    }
    fflush(stderr);
}

Bool TestMap::saveAndLoad() {
    const UnsignedInt frame = TheGameLogic->getFrame();
    const UnsignedInt crcBefore = TheGameLogic->getCRC(CRC_RECALC);
    AsciiString fileName = s_settings.loadFile;
    if (fileName.isEmpty()) {
        const SaveResult saveResult =
            TheGameState->saveGame("TestMapSaveLoad.sav", UnicodeString(L"TestMap"), SaveFileType::normal);
        if (saveResult.saveCode != SC_OK) {
            fprintf(stderr,
                    "TEST_MAP error: the save at frame %u failed (code %d)\n",
                    frame,
                    static_cast<int>(saveResult.saveCode));
            fflush(stderr);
            return FALSE;
        }
        fileName = saveResult.filename;
    }
    // The END version the save names, read back from the file as the load menu
    // reads it (GameState::getSaveGameInfoFromFile throws on a file it cannot read).
    SaveGameInfo savedGameInfo;
    try {
        TheGameState->getSaveGameInfoFromFile(fileName, &savedGameInfo);
    } catch (...) {
        fprintf(stderr, "TEST_MAP error: the save '%s' cannot be read\n", fileName.str());
        fflush(stderr);
        return FALSE;
    }
    AvailableGameInfo availableGameInfo;
    availableGameInfo.filename = fileName;
    availableGameInfo.saveGameInfo.saveFileType = savedGameInfo.saveFileType;
    availableGameInfo.next = nullptr;
    availableGameInfo.prev = nullptr;
    const SaveCode loadCode = TheGameState->loadGame(availableGameInfo);
    if (loadCode != SC_OK) {
        // With the player's reason, when the load gave one.
        fprintf(stderr,
                "TEST_MAP error: loading the save of frame %u failed (code %d) reason='%s'\n",
                frame,
                static_cast<int>(loadCode),
                SaveLoadFailureReason::get().c_str());
        fflush(stderr);
        return FALSE;
    }
    const UnsignedInt crcAfter = TheGameLogic->getCRC(CRC_RECALC);
#if RTS_ZEROHOUR
    const AsciiString& endVersion = savedGameInfo.endVersion;
#else
    // The base game's saves keep no END version (GameState is Zero Hour's).
    const AsciiString endVersion;
#endif
    fprintf(stderr,
            "TEST_MAP save_load frame=%u loaded_frame=%u crc_before=%08X crc_after=%08X file='%s' end_version='%s'\n",
            frame,
            TheGameLogic->getFrame(),
            crcBefore,
            crcAfter,
            fileName.str(),
            endVersion.str());
    fflush(stderr);
    return TRUE;
}

Bool TestMap::playFirstMap() {
    TheWritableGlobalData->m_pendingFile = s_settings.firstMap;
    appendNewGame(TRUE, GAME_SHELL);
    for (Int i = 0; i < 10 && TheGameLogic->getFrame() < 2 && !TheGameEngine->getQuitting(); ++i) {
        TheGameClient->updateHeadless();
        TheMessageStream->propagateMessages();
        TheGameLogic->UPDATE();
    }
    if (!TheGameLogic->isInGame() || TheGameLogic->getFrame() < 2) {
        std::cerr << std::format("TEST_MAP error: the first map '{}' did not start\n", s_settings.firstMap.str());
        return FALSE;
    }
    Int objects = 0;
    for (Object* object = TheGameLogic->getFirstObject(); object; object = object->getNextObject()) {
        ++objects;
    }
    std::cerr << std::format("TEST_MAP first_map map='{}' frames={} objects={}\n",
                             s_settings.firstMap.str(),
                             TheGameLogic->getFrame(),
                             objects);
    TheGameLogic->clearGameData(FALSE);
    return TRUE;
}

Int TestMap::runHeadless() {
    if (s_settings.firstMap.isNotEmpty() && !playFirstMap()) {
        return 1;
    }
    if (!start(TRUE)) {
        return 1;
    }
    s_settings.map.clear();

    const UnsignedInt frames = s_settings.frames > 0 ? static_cast<UnsignedInt>(s_settings.frames) : 300u;
    if (!runFrames(frames)) {
        return 1;
    }

    Player* localPlayer = ThePlayerList ? ThePlayerList->getLocalPlayer() : nullptr;
    Int objects = 0;
    Int localObjects = 0;
    for (Object* obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject()) {
        ++objects;
        if (localPlayer && obj->getControllingPlayer() == localPlayer) {
            ++localObjects;
        }
    }
    printHeadlessDetails();
#if RTS_ZEROHOUR
    // The END triggers: the variables and each trigger's state.
    TheEndTriggers->printTestLines();
#endif
    // The logic CRC after the last frame: two builds that load a
    // map the same way give the same value for the same seed and frames.
    fprintf(stderr,
            "TEST_MAP logic_crc frame=%u crc=%08X\n",
            TheGameLogic->getFrame(),
            TheGameLogic->getCRC(CRC_RECALC));
    // After the CRC: the cells are only read.
    if (s_settings.cells.isNotEmpty()) {
        printCells(s_settings.cells.str());
    }
    // After the CRC: the objects are only read.
    if (s_settings.listObjects.isNotEmpty()) {
        printListedObjects(s_settings.listObjects.str());
    }
    if (s_settings.rallyPoint.isNotEmpty()) {
        printRallyPoint();
    }
    if (s_settings.musicScripts) {
        printMusicScripts();
    }
    if (s_settings.animations.isNotEmpty()) {
        printAnimations(s_settings.animations.str());
    }
    if (s_settings.swallowModules) {
        printSwallowModules();
    }
    // The replay of the game ends here, with its frame count, as a
    // game that is quit ends it (a test replay can be recorded headless: Tests/replays/macos/README.md).
    if (TheRecorder != nullptr && TheRecorder->getMode() == RECORDERMODETYPE_RECORD) {
        TheRecorder->stopRecording();
    }
    if (s_settings.reportObject.isNotEmpty()) {
        printObjectReport(s_settings.reportObject);
    }
    const Bool skirmish = TheGameLogic->getGameMode() == GAME_SKIRMISH;
    const PlayerTemplate* pt = localPlayer ? localPlayer->getPlayerTemplate() : nullptr;
    // A mission may have no objects at all (a cinematic); a skirmish gives the local player its start.
    const Bool ok = TheGameLogic->getFrame() >= frames && (!skirmish || localObjects > 0);
    fprintf(stderr,
            "TEST_MAP %s frames=%u mode=%s players=%d loaded_objects=%d objects=%d local_objects=%d local_faction=%s"
            " start_owned_local=%d start_owned=%d start_owned_skipped=%d\n",
            ok ? "ok" : "error",
            TheGameLogic->getFrame(),
            skirmish ? "skirmish" : "single_player",
            ThePlayerList ? ThePlayerList->getPlayerCount() : 0,
            s_loadedObjects,
            objects,
            localObjects,
            pt ? pt->getName().str() : "-",
            s_startObjectsLocal,
            s_startObjects,
            s_startObjectsSkipped);
    fflush(stderr);
    // -testMapThen: the next map in the same process (start clears the game data).
    if (s_settings.thenMap.isNotEmpty()) {
        s_settings.map = s_settings.thenMap;
        s_settings.thenMap.clear();
        fprintf(stderr, "TEST_MAP then map=%s\n", s_settings.map.str());
        fflush(stderr);
        const Int nextResult = runHeadless();
        return ok ? nextResult : 1;
    }
    return ok ? 0 : 1;
}

// -testMapKill (TestMap.h): a kill as a script's is (Object::kill), with the death type named.
void TestMap::sendKills(UnsignedInt frame) {
    for (const std::vector<std::string>& order: orderList(s_settings.kill)) {
        if (order.size() != 3 || static_cast<UnsignedInt>(atoi(order.at(2).c_str())) != frame) {
            continue;
        }
        Int deathType = 0;
        while (deathType < DEATH_NUM_TYPES && std::string_view(TheDeathNames[deathType]) != order.at(1)) {
            ++deathType;
        }
        Object* object = TheScriptEngine ? TheScriptEngine->getUnitNamed(AsciiString(order.at(0).c_str())) : nullptr;
        // Not a name: the first object of the template of that name (a unit the game built, a jet off its airfield).
        if (object == nullptr) {
            for (Object* candidate = TheGameLogic->getFirstObject(); candidate != nullptr;
                 candidate = candidate->getNextObject()) {
                if (candidate->getTemplate()->getName() == order.at(0).c_str()) {
                    object = candidate;
                    break;
                }
            }
        }
        if (object == nullptr || deathType == DEATH_NUM_TYPES) {
            std::cerr << std::format("TEST_MAP error: -testMapKill '{},{}': no such object or death type\n",
                                     order.at(0),
                                     order.at(1));
            continue;
        }
        std::cerr << std::format("TEST_MAP kill frame={} name={} id={} template={} death={}\n",
                                 frame,
                                 order.at(0),
                                 UnsignedInt(object->getID()),
                                 object->getTemplate()->getName().str(),
                                 order.at(1));
#if RTS_ZEROHOUR
        object->kill(DAMAGE_UNRESISTABLE, static_cast<DeathType>(deathType));
#else
        object->kill();  // the base game's kill takes no death type
#endif
    }
    std::cerr.flush();
}

// -testMapSwallowModules (TestMap.h): each infantry and vehicle template asked of its die modules.
void TestMap::printSwallowModules() {
#if RTS_ZEROHOUR
    const SwallowModulesRule swallowModulesRule;
    const KindOfMaskType kindsNeedingSwallowModules = swallowModulesRule.kindsNeedingSwallowModules();
    Int templates = 0;
    Int withoutRemoval = 0;
    Int withoutSound = 0;
    for (const ThingTemplate* thingTemplate = TheThingFactory->firstTemplate(); thingTemplate != nullptr;
         thingTemplate = thingTemplate->friend_getNextTemplate()) {
        if (!thingTemplate->isAnyKindOf(kindsNeedingSwallowModules)) {
            continue;
        }
        ++templates;
        Bool removesBody = FALSE;
        Bool playsSound = FALSE;
        const ModuleInfo& behaviorModuleInfo = thingTemplate->getBehaviorModuleInfo();
        for (Int moduleIndex = 0; moduleIndex < behaviorModuleInfo.getCount(); ++moduleIndex) {
            const AsciiString moduleClassName = behaviorModuleInfo.getNthName(moduleIndex);
            const ModuleData* moduleData = behaviorModuleInfo.getNthData(moduleIndex);
            if (moduleData == nullptr) {
                continue;
            }
            // The class name says the data's class: a DestroyDie's is a DieModuleData, an FXListDie's an
            // FXListDieModuleData.
            if (moduleClassName == "DestroyDie") {
                const DieModuleData& dieModuleData = *static_cast<const DieModuleData*>(moduleData);
                removesBody =
                    removesBody || swallowModulesRule.removesSwallowedBody(moduleClassName.str(),
                                                                           dieModuleData.m_dieMuxData.m_deathTypes);
            } else if (moduleClassName == "FXListDie") {
                const FXListDieModuleData& fxListDieModuleData = *static_cast<const FXListDieModuleData*>(moduleData);
                playsSound =
                    playsSound || swallowModulesRule.playsSwallowedSound(moduleClassName.str(),
                                                                         fxListDieModuleData.m_dieMuxData.m_deathTypes,
                                                                         fxListDieModuleData.m_defaultDeathFX);
            }
        }
        withoutRemoval += removesBody ? 0 : 1;
        withoutSound += playsSound ? 0 : 1;
        if (!removesBody || !playsSound) {
            std::cerr << std::format("TEST_MAP swallow_modules template={} kind={} removes_body={} plays_sound={}\n",
                                     thingTemplate->getName().str(),
                                     thingTemplate->isKindOf(KINDOF_INFANTRY)  ? "infantry"
                                     : thingTemplate->isKindOf(KINDOF_VEHICLE) ? "vehicle"
                                                                               : "portable_structure",
                                     removesBody ? "yes" : "no",
                                     playsSound ? "yes" : "no");
        }
    }
    std::cerr << std::format("TEST_MAP swallow_modules_summary templates={} without_removal={} without_sound={}\n",
                             templates,
                             withoutRemoval,
                             withoutSound);
    std::cerr.flush();
#endif
}

// -testMapAnimations (TestMap.h).
void TestMap::printAnimations(std::string_view animationNames) {
    for (const std::string& animationName: listItems(animationNames)) {
        const Int frameCount =
            TheDisplay != nullptr ? TheDisplay->getAnimationFrameCount(AsciiString(animationName.c_str())) : -1;
        fprintf(stderr,
                "TEST_MAP animation name=%s found=%s frames=%d\n",
                animationName.c_str(),
                frameCount >= 0 ? "yes" : "no",
                frameCount);
    }
    fflush(stderr);
}

// The animation each Draw module of the object's drawable plays now.
void TestMap::printObjectAnimations(const Object& animatedObject) {
    const Drawable* objectDrawable = animatedObject.getDrawable();
    if (objectDrawable == nullptr) {
        return;
    }
    for (const DrawModule* const* drawModule = objectDrawable->getDrawModules(); *drawModule != nullptr; ++drawModule) {
        const ObjectDrawInterface* objectDrawInterface = (*drawModule)->getObjectDrawInterface();
        if (objectDrawInterface == nullptr) {
            continue;
        }
        const AsciiString animationName = objectDrawInterface->clientOnly_getCurrentAnimationName();
        fprintf(stderr,
                "TEST_MAP object_animation name=%s id=%u frame=%u animation=%s\n",
                animatedObject.getName().isEmpty() ? "-" : animatedObject.getName().str(),
                animatedObject.getID(),
                TheGameLogic->getFrame(),
                animationName.isEmpty() ? "-" : animationName.str());
    }
}
