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

#include "Common/TestMapImpl.h"
#include "Common/TestMapAgentChannel.h"
#include "Common/TestMapFirstMap.h"
#include "Common/TestMapProjectileSighting.h"

#include "Common/AudioEventRTS.h"
#include "Common/BuildAssistant.h"
#include "Common/EndMapReport.h"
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
#include "GameClient/CameraFollowContextImpl.h"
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
#include "GameLogic/Armor.h"
#include "GameLogic/ArmorSet.h"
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
#endif

#include "end_map/utf8_text.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <format>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <typeinfo>
#if !defined(_MSC_VER)
#include <cxxabi.h>
#endif
#include <string_view>
#include <thread>
#include <vector>

TestMapImpl::TestMapImpl(const TestMapSettings& testMapSettings) : testMapSettings(testMapSettings) {}

void TestMapImpl::noteStartPositionObject(const Team* team) {
    if (team == nullptr) {
        ++this->startObjectsSkipped;
        return;
    }
    ++this->startObjects;
    if (ThePlayerList && team->getControllingPlayer() == ThePlayerList->getLocalPlayer()) {
        ++this->startObjectsLocal;
    }
}

Bool TestMapImpl::isRequested() const {
    return this->testMapSettings.map.isNotEmpty();
}

Bool TestMapImpl::isTestPlay() const {
    return this->testPlay;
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
        std::cerr << std::format("TEST_MAP {} lookup='{}' name='{}' official={}\n",
                                 kind,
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
            MapCache::iterator mapCacheEntry = TheMapCache->find(lower);
            if (mapCacheEntry != TheMapCache->end() && !mapCacheEntry->second.m_isOfficial) {
                printMapName(mapCacheEntry->second, "map_list_name");
                TheMapCache->erase(mapCacheEntry);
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
        GameMessage* newGameMessage = toCommandList ? newInstance(GameMessage)(GameMessage::MSG_NEW_GAME)
                                                    : TheMessageStream->appendMessage(GameMessage::MSG_NEW_GAME);
        newGameMessage->appendIntegerArgument(mode);
        newGameMessage->appendIntegerArgument(DIFFICULTY_NORMAL);
        newGameMessage->appendIntegerArgument(0);
        if (toCommandList) {
            TheCommandList->appendMessage(newGameMessage);
        }
    }
}  // namespace

Bool TestMapImpl::start(Bool toCommandList) {
    const TestMapSettings& settings = this->testMapSettings;
    const MapMetaData* mapMetaData = findTestMap(settings.map);
    if (mapMetaData == nullptr) {
        std::cerr << std::format("TEST_MAP error: map '{}' not found (user maps: {})\n",
                                 settings.map.str(),
                                 TheMapCache ? TheMapCache->getUserMapDir().str() : "?");
        return FALSE;
    }

    if (TheGameLogic->isInGame()) {
        TheGameLogic->clearGameData(FALSE);
    }
    this->startObjectsLocal = 0;
    this->startObjects = 0;
    this->startObjectsSkipped = 0;
    this->testPlay = TRUE;

    printMapName(*mapMetaData, "map_name");

    if (!mapMetaData->m_isMultiplayer) {
        // A mission: the map's own players and scripts, like -file.
        std::cerr << std::format("TEST_MAP start map='{}' mode=single_player\n", mapMetaData->m_fileName.str());
        TheWritableGlobalData->m_pendingFile = mapMetaData->m_fileName;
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

    const Int positions = mapMetaData->m_numPlayers;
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

    TheSkirmishGameInfo->setMap(mapMetaData->m_fileName);
    TheSkirmishGameInfo->setMapCRC(mapMetaData->m_CRC);
    TheSkirmishGameInfo->setMapSize(mapMetaData->m_filesize);
    TheSkirmishGameInfo->setSeed(settings.seed != 0 ? settings.seed : GetTickCount());
    TheSkirmishGameInfo->setSuperweaponRestriction(0);
    TheWritableGlobalData->m_mapName = mapMetaData->m_fileName;
    TheSkirmishGameInfo->startGame(0);

    std::cerr << std::format("TEST_MAP start map='{}' mode=skirmish positions={:d} faction={} start={:d} color={:d} "
                             "ai={:d} difficulty={:d}\n",
                             mapMetaData->m_fileName.str(),
                             positions,
                             settings.faction.str(),
                             startPosition + 1,
                             color,
                             aiCount,
                             settings.aiDifficulty);

    InitRandom(TheSkirmishGameInfo->getSeed());
    appendNewGame(toCommandList, GAME_SKIRMISH);
    return TRUE;
}

void TestMapImpl::startQueued() {
    if (!this->isRequested()) {
        return;
    }
    this->start(FALSE);
    this->testMapSettings.map.clear();
}

#if RTS_ZEROHOUR
static void
printIncomeDisplay(const AsciiString& objectType, const UnicodeString& text, Int income, void* /*userData*/) {
    AsciiString label;
    label.translate(text);
    std::cerr << std::format("TEST_MAP oil_income_display type='{}' text='{}' income={:d}\n",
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
        std::cerr << std::format("TEST_MAP player index={:d} name='{}' money={:d} earned={:d}\n",
                                 i,
                                 TheNameKeyGenerator->keyToName(player->getPlayerNameKey()).str(),
                                 player->getMoney()->countMoney(),
                                 player->getScoreKeeper()->getTotalMoneyEarned());
    }

    // By object type: the number of drawables and the tint (the drawables' template's).
    std::map<AsciiString, std::pair<Int, RGBColor>> tintedDrawables;
    for (Drawable* drawable = TheGameClient->firstDrawable(); drawable; drawable = drawable->getNextDrawable()) {
        if (const RGBColor* tint = drawable->getTemplate()->getColorTint()) {
            std::pair<Int, RGBColor>& entry = tintedDrawables[drawable->getTemplate()->getName()];
            ++entry.first;
            entry.second = *tint;
        }
    }
    for (const auto& [objectType, drawables]: tintedDrawables) {
        std::cerr << std::format("TEST_MAP color_tint object={} drawables={:d} R={:.3f} G={:.3f} B={:.3f}\n",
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
                std::cerr << std::format(
                    "TEST_MAP superweapon_timer player={:d} power={} object={:d} public_timer={} label={} found={}\n",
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
        std::cerr << std::format("TEST_MAP deposit_amount type={} amount={:d} ini={:d}\n",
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
        std::cerr << std::format("TEST_MAP object {} template=no\n", name.str());
        return;
    }
    const ThingTemplate* thingTemplate = static_cast<const ThingTemplate*>(master->getFinalOverride());
    Int placed = 0;
    for (Object* object = TheGameLogic->getFirstObject(); object; object = object->getNextObject()) {
        if (object->getTemplate()->getName() == name) {
            ++placed;
        }
    }
    AsciiString builders;
    if (TheControlBar) {
        for (const ThingTemplate* candidateTemplate = TheThingFactory->firstTemplate(); candidateTemplate;
             candidateTemplate = candidateTemplate->friend_getNextTemplate()) {
            const ThingTemplate* finalTemplate =
                static_cast<const ThingTemplate*>(candidateTemplate->getFinalOverride());
            const CommandSet* commandSet = TheControlBar->findCommandSet(finalTemplate->friend_getCommandSetString());
            for (Int i = 0; commandSet && i < MAX_COMMANDS_PER_SET; ++i) {
                const CommandButton* button = commandSet->getCommandButton(i);
                if (button &&
                    (button->getCommandType() == GUI_COMMAND_UNIT_BUILD ||
                     button->getCommandType() == GUI_COMMAND_DOZER_CONSTRUCT) &&
                    button->getThingTemplate() && button->getThingTemplate()->getName() == name) {
                    AsciiString entry;
                    entry.format("%s%s:%d", builders.isEmpty() ? "" : ",", candidateTemplate->getName().str(), i + 1);
                    builders.concat(entry);
                }
            }
        }
    }
    const RGBColor* tint = thingTemplate->getColorTint();
    // What a map's INI may change of the game's object for its game (END-SANDWORM-PLAN.md 3.6): its modules
    // (AddModule) and the armor of its default armor set (Armor), as the share of small arms damage it takes.
    Real smallArmsDamage = 1.0f;
    if (const ArmorTemplateSet* armorTemplateSet = thingTemplate->findArmorTemplateSet(ArmorSetFlags())) {
        if (const ArmorTemplate* armorTemplate = armorTemplateSet->getArmorTemplate()) {
            smallArmsDamage = armorTemplate->adjustDamage(DAMAGE_SMALL_ARMS, 1.0f);
        }
    }
    std::cerr << std::format(
        "TEST_MAP object {} template=yes cost={:d} scale={:.3f} tint={:.3f},{:.3f},{:.3f} placed={:d} built_by={}"
        " behavior_modules={:d} small_arms_damage={:.3f}\n",
        name.str(),
        static_cast<Int>(thingTemplate->friend_getBuildCost()),
        thingTemplate->getAssetScale(),
        tint ? tint->red : 1.0f,
        tint ? tint->green : 1.0f,
        tint ? tint->blue : 1.0f,
        placed,
        builders.isEmpty() ? "-" : builders.str(),
        thingTemplate->getBehaviorModuleInfo().getCount(),
        smallArmsDamage);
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
        std::cerr << std::format("TEST_MAP cell x={:.1f} y={:.1f} type=none\n", x, y);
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
        std::cerr << std::format(
            "TEST_MAP cell x={:.1f} y={:.1f} type=outside ground_z={:.3f} water='{}' water_z={:.3f} underwater={}\n",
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
    std::cerr << std::format(
        "TEST_MAP cell x={:.1f} y={:.1f} cell={:d},{:d} type={} ground_z={:.3f} water='{}' water_z={:.3f} underwater={}"
        " ground_locomotor={} water_locomotor={}\n",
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
            std::cerr << std::format("TEST_MAP error: -testMapCells point '{}' is not x,y\n", point.c_str());
            continue;
        }
        const char* rest = end + 1;
        const Real y = std::strtof(rest, &end);
        if (end == rest || *end != '\0') {
            std::cerr << std::format("TEST_MAP error: -testMapCells point '{}' is not x,y\n", point.c_str());
            continue;
        }
        printCell(x, y);
    }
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
    std::cerr << std::format("TEST_MAP list_text object={:d} template={} field=display_name label=- found={}\n",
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
        std::cerr << std::format("TEST_MAP list_text object={:d} template={} field={}:{} label={} found={}\n",
                                 objectId,
                                 thingTemplate.getName().str(),
                                 button.getName().str(),
                                 field,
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
    std::cerr << std::format(
        "TEST_MAP list_object id={:d} template={} name='{}' player={:d} player_name='{}' x={:.1f} y={:.1f} z={:.1f}"
        " over_water={} disabled={} underpowered={} contained={} shroud={} radar={} health={:.1f} max_health={:.1f} "
        "radius={:.3f} crc={:08X} exact={:.9g},{:.9g},{:.9g},{:.9g} velocity={:.9g},{:.9g},{:.9g}"
        " team='{}' veterancy={:d} experience={:d} trainable={}\n",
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
    std::cerr << std::format("TEST_MAP lost_unit_announced id={:d} template={} {}\n",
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
            std::cerr << std::format(
                "TEST_MAP launch object={:d} template={} slot={:d} weapon={} projectile={} projectile_scale={:.3f}"
                " barrel={:d} barrels={:d} offset={:.1f},{:.1f},{:.1f}\n",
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
        std::cerr << std::format(
            "TEST_MAP list_template object={:d} template={} scale={:.3f} vision={:.1f} shroud_clearing={:.1f}"
            " voice_select={} voice_select_event={} sound_enter={} sound_enter_event={} sound_exit={} "
            "sound_exit_event={}"
            " house_color={} weapons={} button_image={} portrait={} draw_models={}\n",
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
                std::cerr << upgradeLine;
                continue;
            }
            const ThingTemplate* unit = entry->getProductionObject();
            if (unit == nullptr) {
                continue;
            }
            const Image* image = unit->getButtonImage();
            std::cerr << std::format(
                "TEST_MAP list_production object={:d} builds={} cost={:d} frames={:d} image={} percent={:.1f}\n",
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
        std::cerr << std::format(
            "TEST_MAP list_button object={:d} slot={:d} button={} builds={} prerequisites={} can_make={} image={}\n",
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
        std::cerr << std::format("TEST_MAP model_cameo image={} models={} size={:d}x{:d} picture={:d}x{:d} "
                                 "model_pixels={:d} pixels_crc={:08X} "
                                 "cached={} warnings={:d} cache_file={}\n",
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
            std::cerr << std::format("TEST_MAP model_cameo_warning image={} {}\n",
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
                timers += std::format("{}{}={:.1f}",
                                      timers.empty() ? "" : ";",
                                      action->getParameter(0)->getString().str(),
                                      action->getParameter(1)->getReal());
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
                std::cerr << std::format(
                    "TEST_MAP music_after_track script='{}' track='{}' counter='{}' value={:d} timers='{}'\n",
                    script->getName().str(),
                    completed->getParameter(0)->getString().str(),
                    counter != nullptr ? counter->getParameter(0)->getString().str() : "",
                    counter != nullptr ? counter->getParameter(2)->getInt() : -1,
                    timers.c_str());
            } else if (expired != nullptr && counter != nullptr) {
                std::cerr << std::format("TEST_MAP music_on_timer script='{}' timer='{}' counter='{}' value={:d}\n",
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

// The animation each Draw module of the object's drawable plays now.
static void printObjectAnimations(const Object& animatedObject) {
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
        std::cerr << std::format("TEST_MAP object_animation name={} id={:d} frame={:d} animation={}\n",
                                 animatedObject.getName().isEmpty() ? "-" : animatedObject.getName().str(),
                                 UnsignedInt(animatedObject.getID()),
                                 TheGameLogic->getFrame(),
                                 animationName.isEmpty() ? "-" : animationName.str());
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
            printObjectAnimations(*object);
        }
    }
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
            bytes += std::format("{:02X}", UnsignedInt(byte[index]));
        }
        std::cerr << std::format("TEST_MAP crc_trace n={:d} section={} snapshot={} size={:d} crc={:08X} bytes={}\n",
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

// -testMapCrcLog <first>-<last> (TestMap.h).
Bool TestMapImpl::isCrcLogFrame(UnsignedInt frame) const {
    const std::string_view range(this->testMapSettings.crcLog.str());
    if (range.empty()) {
        return FALSE;
    }
    const size_t dash = range.find('-');
    const UnsignedInt first = UnsignedInt(std::atoi(std::string(range.substr(0, dash)).c_str()));
    const UnsignedInt last =
        dash == std::string_view::npos ? first : UnsignedInt(std::atoi(std::string(range.substr(dash + 1)).c_str()));
    return frame >= first && frame <= last;
}

// A frame's -testMapCrcLog lines (one per object) are put together and written to stderr at once: a write a frame, not
// a write a line into the unbuffered stderr (the update-order test's 100000 lines took minutes on a hard disk).
void TestMapImpl::printFrameCrc() const {
    const UnsignedInt frame = TheGameLogic->getFrame();
    if (this->isCrcLogFrame(frame)) {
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
        std::cerr << frameLines;
    }
    if (this->testMapSettings.crcTraceFrame > 0 && frame == UnsignedInt(this->testMapSettings.crcTraceFrame)) {
        CrcTraceXfer crcTraceXfer;
        crcTraceXfer.open("TestMapCrcTrace");
        for (Int index = 0; index < Int(LogicCrcSection::Count); ++index) {
            const LogicCrcSection section = LogicCrcSection(index);
            crcTraceXfer.setSection(logicCrcSectionName(section));
            xferLogicCrcSection(crcTraceXfer, section);
        }
        crcTraceXfer.close();
    }
}

// -testMapRallyPoint (TestMap.h).
std::vector<std::string> TestMapImpl::rallyPointFields() const {
    std::vector<std::string> fields;
    std::string field;
    for (const char character: std::string_view(this->testMapSettings.rallyPoint.str())) {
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

UnsignedInt TestMapImpl::rallyPointFrame() const {
    const std::vector<std::string> fields = this->rallyPointFields();
    return fields.size() == 4 ? static_cast<UnsignedInt>(atoi(fields.at(3).c_str())) : 0u;
}

Bool TestMapImpl::runFrames(UnsignedInt frames) {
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
            std::cerr << "TEST_MAP error: the map did not start\n";
            return FALSE;
        }
        const EndMapReport endMapReport;
        endMapReport.print();

        // The objects of the map itself (and the players' starting buildings and units).
        this->loadedObjects = 0;
        for (Object* object = TheGameLogic->getFirstObject(); object; object = object->getNextObject()) {
            ++this->loadedObjects;
        }
        Bool saved = FALSE;
        Bool rallied = this->testMapSettings.rallyPoint.isEmpty();
        // -testMapAgent: the playing program's view and orders.
        std::unique_ptr<TestMapAgentChannel> agentChannel;
        if (this->testMapSettings.agentFrames > 0) {
            agentChannel = std::make_unique<TestMapAgentChannel>(std::cin,
                                                                 std::cout,
                                                                 UnsignedInt(this->testMapSettings.agentFrames),
                                                                 this->testMapSettings.agentCounters.str());
        }
        // -testMapRealTime: each frame starts at its time of a game at normal speed.
        const std::chrono::steady_clock::duration frameDuration =
            std::chrono::microseconds(1000000 / LOGICFRAMES_PER_SECOND);
        std::chrono::steady_clock::time_point nextFrame = std::chrono::steady_clock::now();
        while (TheGameLogic->getFrame() < frames && !TheGameEngine->getQuitting()) {
            if (this->testMapSettings.realTime) {
                std::this_thread::sleep_until(nextFrame);
                nextFrame = std::max(nextFrame + frameDuration, std::chrono::steady_clock::now() - frameDuration);
            }
            if (!rallied && TheGameLogic->getFrame() >= this->rallyPointFrame()) {
                rallied = TRUE;
                this->sendRallyPoint();
            }
            this->updateOrders();
            if (agentChannel) {
                agentChannel->update(TheGameLogic->getFrame());
                if (agentChannel->hasQuit()) {
                    break;
                }
            }
            if (!saved && this->testMapSettings.saveFrame > 0 &&
                TheGameLogic->getFrame() >= static_cast<UnsignedInt>(this->testMapSettings.saveFrame)) {
                saved = TRUE;
                if (!this->saveAndLoad()) {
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
            this->printFrameCrc();
        }
    } catch (const INIException& iniException) {
        // A malformed map ends the game here as GameEngine::execute
        // ends it in a windowed game (a map.ini, or an END map's trigger rows, END-TRIGGERS-DESIGN.md 10.1).
        std::cerr << std::format("TEST_MAP error: the map load failed: {}\n",
                                 iniException.mFailureMessage ? iniException.mFailureMessage : "")
                  << std::flush;  // before the crash
        if (iniException.mFailureMessage) {
            RELEASE_CRASH((iniException.mFailureMessage));
        } else {
            RELEASE_CRASH(("Uncaught Exception in GameEngine::update"));
        }
    }
    return TRUE;
}

void TestMapImpl::sendRallyPoint() const {
    const std::vector<std::string> fields = this->rallyPointFields();
    Object* object = fields.size() == 4 && TheScriptEngine
                         ? TheScriptEngine->getUnitNamed(AsciiString(fields.at(0).c_str()))
                         : nullptr;
    if (object == nullptr) {
        std::cerr << std::format("TEST_MAP error: -testMapRallyPoint '{}': no such object (name,x,y,frame)\n",
                                 this->testMapSettings.rallyPoint.str());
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

void TestMapImpl::sendBuildOrders(UnsignedInt frame) const {
    for (const std::vector<std::string>& order: orderList(this->testMapSettings.build)) {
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
            this->sendConstructionOrder(
                frame,
                object,
                button,
                Coord2D{static_cast<Real>(atof(order.at(3).c_str())), static_cast<Real>(atof(order.at(4).c_str()))});
            continue;
        }
        // "producer,button,frame" of a player upgrade's button: the research queued as its click queues it.
        if (object != nullptr && button != nullptr && button->getCommandType() == GUI_COMMAND_PLAYER_UPGRADE) {
            this->sendUpgradeOrder(frame, *object, *button);
            continue;
        }
        ProductionUpdateInterface* production = object ? object->getProductionUpdateInterface() : nullptr;
        if (unit == nullptr || production == nullptr) {
            std::cerr << std::format("TEST_MAP error: -testMapBuild '{},{}': no such producer or build button\n",
                                     order.at(0).c_str(),
                                     order.at(1).c_str());
            continue;
        }
        // What ControlBar::processCommandUI does for a UNIT_BUILD button of the selected producer.
        const CanMakeType canMake = TheBuildAssistant->canMakeUnit(object, unit);
        std::cerr << std::format("TEST_MAP build frame={:d} object={:d} button={} builds={} can_make={}\n",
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
}

void TestMapImpl::sendUpgradeOrder(UnsignedInt frame, Object& producer, const CommandButton& upgradeButton) const {
    const UpgradeTemplate* upgradeTemplate = upgradeButton.getUpgradeTemplate();
    ProductionUpdateInterface* production = producer.getProductionUpdateInterface();
    Player* producerPlayer = producer.getControllingPlayer();
    if (upgradeTemplate == nullptr || production == nullptr || producerPlayer == nullptr ||
        TheUpgradeCenter == nullptr) {
        const std::string errorLine =
            std::format("TEST_MAP error: -testMapBuild '{}': no upgrade, producer or player\n",
                        upgradeButton.getName().str());
        std::cerr << errorLine;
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
    std::cerr << buildLine;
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

void TestMapImpl::sendConstructionOrder(UnsignedInt frame,
                                        Object* dozer,
                                        const CommandButton* button,
                                        const Coord2D& where) const {
    const ThingTemplate* structure = button ? button->getThingTemplate() : nullptr;
    if (dozer == nullptr || structure == nullptr || button->getCommandType() != GUI_COMMAND_DOZER_CONSTRUCT) {
        std::cerr << std::format("TEST_MAP error: -testMapBuild: no such dozer or construct button at frame {:d}\n",
                                 frame);
        return;
    }
    const CanMakeType canMake = TheBuildAssistant->canMakeUnit(dozer, structure);
    std::cerr << std::format(
        "TEST_MAP build frame={:d} object={:d} button={} builds={} can_make={} x={:.1f} y={:.1f}\n",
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

void TestMapImpl::lookAtObjects(UnsignedInt frame) const {
    for (const std::vector<std::string>& order: orderList(this->testMapSettings.lookAt)) {
        if ((order.size() != 2 && order.size() != 5) || static_cast<UnsignedInt>(atoi(order.at(1).c_str())) != frame) {
            continue;
        }
        const Object* object =
            TheScriptEngine ? TheScriptEngine->getUnitNamed(AsciiString(order.at(0).c_str())) : nullptr;
        if (object == nullptr || TheTacticalView == nullptr) {
            std::cerr << std::format("TEST_MAP error: -testMapLookAt '{}': no such object\n", order.at(0).c_str());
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
        std::cerr << std::format("TEST_MAP look_at frame={:d} object={} x={:.1f} y={:.1f} zoom={:.2f}\n",
                                 frame,
                                 order.at(0).c_str(),
                                 position.x,
                                 position.y,
                                 zoom);
    }
}

void TestMapImpl::moveCamera(UnsignedInt frame) const {
    for (const std::vector<std::string>& order: orderList(this->testMapSettings.cameraAt)) {
        if ((order.size() != 3 && order.size() != 4) || static_cast<UnsignedInt>(atoi(order.at(2).c_str())) != frame) {
            continue;
        }
        if (TheTacticalView == nullptr) {
            std::cerr << "TEST_MAP error: -testMapCameraAt: no tactical view\n";
            continue;
        }
        Coord3D position;
        position.x = static_cast<Real>(atof(order.at(0).c_str()));
        position.y = static_cast<Real>(atof(order.at(1).c_str()));
        position.z = TheTerrainLogic ? TheTerrainLogic->getGroundHeight(position.x, position.y) : 0.0f;
        const Real zoom = order.size() == 4 ? static_cast<Real>(atof(order.at(3).c_str())) : 1.0f;
        TheTacticalView->setZoom(zoom);
        TheTacticalView->lookAt(&position);
        std::cerr << std::format("TEST_MAP camera_at frame={:d} x={:.1f} y={:.1f} zoom={:.2f}\n",
                                 frame,
                                 position.x,
                                 position.y,
                                 zoom);
    }
}

void TestMapImpl::printRoads(UnsignedInt frame) {
    Int segments = 0;
    Int misplaced = 0;
    Real farthest = 0.0f;
    if (TheTerrainVisual == nullptr || !TheTerrainVisual->getMisplacedRoadSegments(&segments, &misplaced, &farthest)) {
        return;
    }
    if (segments == this->printedRoadSegments && misplaced == this->printedMisplacedRoadSegments) {
        return;
    }
    this->printedRoadSegments = segments;
    this->printedMisplacedRoadSegments = misplaced;
    std::cerr << std::format("TEST_MAP roads frame={:d} segments={:d} misplaced={:d} farthest={:.0f}\n",
                             frame,
                             segments,
                             misplaced,
                             farthest);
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
void TestMapImpl::sendAttackOrders(UnsignedInt frame) const {
    for (const std::vector<std::string>& order: orderList(this->testMapSettings.attack)) {
        if ((order.size() != 3 && order.size() != 4) || static_cast<UnsignedInt>(atoi(order.at(2).c_str())) != frame) {
            continue;
        }
        // A fourth field "force": the Ctrl click, a force attack (MSG_DO_FORCE_ATTACK_OBJECT), on a neutral or own object too.
        const Bool forced = order.size() == 4 && order.at(3) == "force";
        Object* object = TheScriptEngine ? TheScriptEngine->getUnitNamed(AsciiString(order.at(0).c_str())) : nullptr;
        Object* target = TheScriptEngine ? TheScriptEngine->getUnitNamed(AsciiString(order.at(1).c_str())) : nullptr;
        if (object == nullptr || target == nullptr) {
            std::cerr << std::format("TEST_MAP error: -testMapAttack '{},{}': no such object or target\n",
                                     order.at(0).c_str(),
                                     order.at(1).c_str());
            continue;
        }
        const CanAttackResult canAttack =
            object->getAbleToAttackSpecificObject(forced ? ATTACK_NEW_TARGET_FORCED : ATTACK_NEW_TARGET,
                                                  target,
                                                  CMD_FROM_PLAYER);
        std::cerr << std::format("TEST_MAP attack frame={:d} object={:d} target={:d} forced={} can_attack={}\n",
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
    for (const std::vector<std::string>& order: orderList(this->testMapSettings.attackGround)) {
        if (order.size() != 4 || static_cast<UnsignedInt>(atoi(order.at(3).c_str())) != frame) {
            continue;
        }
        Object* object = TheScriptEngine ? TheScriptEngine->getUnitNamed(AsciiString(order.at(0).c_str())) : nullptr;
        if (object == nullptr) {
            std::cerr << std::format("TEST_MAP error: -testMapAttackGround '{}': no such object\n",
                                     order.at(0).c_str());
            continue;
        }
        Coord3D position;
        position.x = static_cast<Real>(atof(order.at(1).c_str()));
        position.y = static_cast<Real>(atof(order.at(2).c_str()));
        position.z = TheTerrainLogic ? TheTerrainLogic->getGroundHeight(position.x, position.y) : 0.0f;
        const CanAttackResult canAttack =
            object->getAbleToUseWeaponAgainstTarget(ATTACK_NEW_TARGET, nullptr, &position, CMD_FROM_PLAYER);
        std::cerr << std::format(
            "TEST_MAP attack_ground frame={:d} object={:d} x={:.1f} y={:.1f} z={:.1f} can_attack={}\n",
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
}

// Each weapon's last shot frame as seen at the previous logic frame, by object and slot.
// -testMapSelect and -testMapMove: a drag selection and a right click on the ground,
// with the voices the player hears (the owner's playtest of 15/12/2026: two move voices at once).
void TestMapImpl::sendSelectAndMoveOrders(UnsignedInt frame) const {
    for (const std::vector<std::string>& order: orderList(this->testMapSettings.select)) {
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
                std::cerr << std::format("TEST_MAP error: -testMapSelect '{}': no such object\n", name.c_str());
                continue;
            }
            TheInGameUI->selectDrawable(object->getDrawable());
            selection->appendObjectIDArgument(object->getID());
        }
        std::cerr << std::format("TEST_MAP select frame={:d} count={:d}\n", frame, TheInGameUI->getSelectCount());
    }
    for (const std::vector<std::string>& order: orderList(this->testMapSettings.move)) {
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
        std::cerr << std::format("TEST_MAP move frame={:d} x={:.1f} y={:.1f} selected={:d} messages={:d}\n",
                                 frame,
                                 position.x,
                                 position.y,
                                 TheInGameUI->getSelectCount(),
                                 moveMessages);
    }
}

void TestMapImpl::printShots(UnsignedInt frame) {
    const std::vector<std::string> names = listItems(this->testMapSettings.shots.str());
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
            const auto seen = this->lastShotFrames.find(key);
            if (seen != this->lastShotFrames.end() && seen->second != lastShotFrame) {
                std::cerr << std::format("TEST_MAP shot frame={:d} object={:d} template={} slot={:d} weapon={}\n",
                                         lastShotFrame,
                                         UnsignedInt(object->getID()),
                                         object->getTemplate()->getName().str(),
                                         slot + 1,
                                         weapon->getName().str());
            }
            this->lastShotFrames[key] = lastShotFrame;
        }
    }
    (void)frame;
}

void TestMapImpl::printProjectiles(UnsignedInt frame) {
    const std::vector<std::string> names = listItems(this->testMapSettings.projectiles.str());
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
        const AIUpdateInterface* aiUpdateInterface = object->getAIUpdateInterface();
        if (const Object* victim = aiUpdateInterface != nullptr ? aiUpdateInterface->getCurrentVictim() : nullptr) {
            sighting.victim = UnsignedInt(victim->getID());
            sighting.target = *victim->getPosition();
            sighting.targetRadius = victim->getGeometryInfo().getBoundingCircleRadius();
        } else if (aiUpdateInterface != nullptr && aiUpdateInterface->getGoalPosition() != nullptr) {
            sighting.target = *aiUpdateInterface->getGoalPosition();
        }
        std::cerr << std::format(
            "TEST_MAP projectile frame={:d} id={:d} template={} launcher={:d} x={:.1f} y={:.1f} z={:.1f} victim={:d}"
            " target={:.1f},{:.1f},{:.1f}\n",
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
    for (const auto& [id, sighting]: this->projectileSightings) {
        if (sightings.count(id) != 0) {
            continue;
        }
        const Real deltaX = sighting.position.x - sighting.target.x;
        const Real deltaY = sighting.position.y - sighting.target.y;
        const Real distance = sqrtf(deltaX * deltaX + deltaY * deltaY) - sighting.targetRadius;
        std::cerr << std::format("TEST_MAP projectile_end frame={:d} id={:d} template={} launcher={:d} x={:.1f} "
                                 "y={:.1f} z={:.1f} victim={:d}"
                                 " target={:.1f},{:.1f},{:.1f} target_radius={:.1f} distance_to_target={:.1f}\n",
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
    this->projectileSightings = std::move(sightings);
}

void TestMapImpl::updateOrders() {
    if (!this->testPlay || TheGameLogic == nullptr || !TheGameLogic->isInGame() || TheGameLogic->isInShellGame()) {
        return;
    }
    const UnsignedInt frame = TheGameLogic->getFrame();
    if (frame == this->ordersFrame) {
        return;
    }
    this->ordersFrame = frame;
    if (this->testMapSettings.build.isNotEmpty()) {
        this->sendBuildOrders(frame);
    }
    if (this->testMapSettings.roads) {
        this->printRoads(frame);
    }
    if (this->testMapSettings.lookAt.isNotEmpty()) {
        this->lookAtObjects(frame);
    }
    if (this->testMapSettings.cameraAt.isNotEmpty()) {
        this->moveCamera(frame);
    }
    if (this->testMapSettings.attack.isNotEmpty() || this->testMapSettings.attackGround.isNotEmpty()) {
        this->sendAttackOrders(frame);
    }
    if (this->testMapSettings.select.isNotEmpty() || this->testMapSettings.move.isNotEmpty()) {
        this->sendSelectAndMoveOrders(frame);
    }
    if (this->testMapSettings.kill.isNotEmpty()) {
        this->sendKills(frame);
    }
    if (this->testMapSettings.follow.isNotEmpty()) {
        this->pressFollowKey(frame);
    }
    if (this->testMapSettings.shots.isNotEmpty()) {
        this->printShots(frame);
    }
    if (this->testMapSettings.projectiles.isNotEmpty()) {
        this->printProjectiles(frame);
    }
    if (this->testMapSettings.trackObjectsFrames > 0 && this->testMapSettings.listObjects.isNotEmpty() &&
        frame % UnsignedInt(this->testMapSettings.trackObjectsFrames) == 0) {
        this->printTrackedObjects(frame);
    }
}

void TestMapImpl::printTrackedObjects(UnsignedInt frame) const {
    const std::vector<std::string> names = listItems(this->testMapSettings.listObjects.str());
    for (Object* object = TheGameLogic->getFirstObject(); object != nullptr; object = object->getNextObject()) {
        if (std::find(names.begin(), names.end(), object->getTemplate()->getName().str()) == names.end()) {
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
        std::cerr << std::format(
            "TEST_MAP track_object frame={:d} id={:d} template={} player_name='{}' x={:.1f} y={:.1f} over_water={} "
            "contained={} passengers={:d} team='{}' z={:.1f} ground_z={:.1f} water_z={:.1f} using_ability={} "
            "model_conditions={}\n",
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
}

void TestMapImpl::printRallyPoint() const {
    const std::vector<std::string> fields = this->rallyPointFields();
    Object* object = fields.size() == 4 && TheScriptEngine
                         ? TheScriptEngine->getUnitNamed(AsciiString(fields.at(0).c_str()))
                         : nullptr;
    ExitInterface* exitInterface = object ? object->getObjectExitInterface() : nullptr;
    const Coord3D* rallyPoint = exitInterface ? exitInterface->getRallyPoint() : nullptr;
    if (rallyPoint == nullptr) {
        std::cerr << std::format("TEST_MAP rally_point object={} set=no\n",
                                 fields.empty() ? "-" : fields.at(0).c_str());
    } else {
        std::cerr << std::format("TEST_MAP rally_point object={} set=yes x={:.1f} y={:.1f}\n",
                                 fields.at(0).c_str(),
                                 rallyPoint->x,
                                 rallyPoint->y);
    }
}

Bool TestMapImpl::saveAndLoad() const {
    const UnsignedInt frame = TheGameLogic->getFrame();
    const UnsignedInt crcBefore = TheGameLogic->getCRC(CRC_RECALC);
    AsciiString fileName = this->testMapSettings.loadFile;
    if (fileName.isEmpty()) {
        const SaveResult saveResult =
            TheGameState->saveGame("TestMapSaveLoad.sav", UnicodeString(L"TestMap"), SaveFileType::normal);
        if (saveResult.saveCode != SC_OK) {
            std::cerr << std::format("TEST_MAP error: the save at frame {:d} failed (code {:d})\n",
                                     frame,
                                     static_cast<int>(saveResult.saveCode));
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
        std::cerr << std::format("TEST_MAP error: the save '{}' cannot be read\n", fileName.str());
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
        std::cerr << std::format("TEST_MAP error: loading the save of frame {:d} failed (code {:d}) reason='{}'\n",
                                 frame,
                                 static_cast<int>(loadCode),
                                 SaveLoadFailureReason::get().c_str());
        return FALSE;
    }
    const UnsignedInt crcAfter = TheGameLogic->getCRC(CRC_RECALC);
#if RTS_ZEROHOUR
    const AsciiString& endVersion = savedGameInfo.endVersion;
#else
    // The base game's saves keep no END version (GameState is Zero Hour's).
    const AsciiString endVersion;
#endif
    std::cerr << std::format("TEST_MAP save_load frame={:d} loaded_frame={:d} crc_before={:08X} crc_after={:08X} "
                             "file='{}' end_version='{}'\n",
                             frame,
                             TheGameLogic->getFrame(),
                             crcBefore,
                             crcAfter,
                             fileName.str(),
                             endVersion.str());
    return TRUE;
}

Int TestMapImpl::runHeadless() {
    if (this->testMapSettings.firstMap.isNotEmpty()) {
        const TestMapFirstMap testMapFirstMap(this->testMapSettings.firstMap);
        if (!testMapFirstMap.play()) {
            return 1;
        }
    }
    if (!this->start(TRUE)) {
        return 1;
    }
    this->testMapSettings.map.clear();

    const UnsignedInt frames =
        this->testMapSettings.frames > 0 ? static_cast<UnsignedInt>(this->testMapSettings.frames) : 300u;
    if (!this->runFrames(frames)) {
        return 1;
    }

    Player* localPlayer = ThePlayerList ? ThePlayerList->getLocalPlayer() : nullptr;
    Int objects = 0;
    Int localObjects = 0;
    for (Object* object = TheGameLogic->getFirstObject(); object; object = object->getNextObject()) {
        ++objects;
        if (localPlayer && object->getControllingPlayer() == localPlayer) {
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
    std::cerr << std::format("TEST_MAP logic_crc frame={:d} crc={:08X}\n",
                             TheGameLogic->getFrame(),
                             TheGameLogic->getCRC(CRC_RECALC));
    // After the CRC: the cells are only read.
    if (this->testMapSettings.cells.isNotEmpty()) {
        printCells(this->testMapSettings.cells.str());
    }
    // After the CRC: the objects are only read.
    if (this->testMapSettings.listObjects.isNotEmpty()) {
        printListedObjects(this->testMapSettings.listObjects.str());
    }
    if (this->testMapSettings.rallyPoint.isNotEmpty()) {
        this->printRallyPoint();
    }
    if (this->testMapSettings.musicScripts) {
        printMusicScripts();
    }
    if (this->testMapSettings.animations.isNotEmpty()) {
        this->printAnimations(this->testMapSettings.animations.str());
    }
    // The replay of the game ends here, with its frame count, as a
    // game that is quit ends it (a test replay can be recorded headless: Tests/replays/macos/README.md).
    if (TheRecorder != nullptr && TheRecorder->getMode() == RECORDERMODETYPE_RECORD) {
        TheRecorder->stopRecording();
    }
    if (this->testMapSettings.reportObject.isNotEmpty()) {
        printObjectReport(this->testMapSettings.reportObject);
    }
    const Bool skirmish = TheGameLogic->getGameMode() == GAME_SKIRMISH;
    const PlayerTemplate* localPlayerTemplate = localPlayer ? localPlayer->getPlayerTemplate() : nullptr;
    // A mission may have no objects at all (a cinematic); a skirmish gives the local player its start.
    const Bool ok = TheGameLogic->getFrame() >= frames && (!skirmish || localObjects > 0);
    std::cerr << std::format("TEST_MAP {} frames={:d} mode={} players={:d} loaded_objects={:d} objects={:d} "
                             "local_objects={:d} local_faction={}"
                             " start_owned_local={:d} start_owned={:d} start_owned_skipped={:d}\n",
                             ok ? "ok" : "error",
                             TheGameLogic->getFrame(),
                             skirmish ? "skirmish" : "single_player",
                             ThePlayerList ? ThePlayerList->getPlayerCount() : 0,
                             this->loadedObjects,
                             objects,
                             localObjects,
                             localPlayerTemplate ? localPlayerTemplate->getName().str() : "-",
                             this->startObjectsLocal,
                             this->startObjects,
                             this->startObjectsSkipped);
    // -testMapThen: the next map in the same process (start clears the game data).
    if (this->testMapSettings.thenMap.isNotEmpty()) {
        this->testMapSettings.map = this->testMapSettings.thenMap;
        this->testMapSettings.thenMap.clear();
        std::cerr << std::format("TEST_MAP then map={}\n", this->testMapSettings.map.str());
        const Int nextResult = this->runHeadless();
        return ok ? nextResult : 1;
    }
    return ok ? 0 : 1;
}

// -testMapKill (TestMap.h): a kill as a script's is (Object::kill), with the death type named.
void TestMapImpl::sendKills(UnsignedInt frame) const {
    for (const std::vector<std::string>& order: orderList(this->testMapSettings.kill)) {
        if (order.size() != 3 || static_cast<UnsignedInt>(atoi(order.at(2).c_str())) != frame) {
            continue;
        }
        Int deathType = 0;
        while (deathType < DEATH_NUM_TYPES && std::string_view(TheDeathNames[deathType]) != order.at(1)) {
            ++deathType;
        }
        Object* object = TheScriptEngine ? TheScriptEngine->getUnitNamed(AsciiString(order.at(0).c_str())) : nullptr;
        // Not a name: the first object of the template of that name (a unit the game built).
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
}

// -testMapFollow (TestMap.h): the message F's binding sends (MetaEventTranslator), handled by the command translator
// as the key's is; the followed object as the follow itself reads it (CameraFollowContextImpl).
void TestMapImpl::pressFollowKey(UnsignedInt frame) {
    CameraFollowContextImpl cameraFollowContext;
    const ObjectID followedObjectId = cameraFollowContext.getFollowedObjectId();
    if (followedObjectId != this->printedFollowedObjectId) {
        this->printedFollowedObjectId = followedObjectId;
        std::cerr << std::format("TEST_MAP camera_follow frame={} object={}\n", frame, UnsignedInt(followedObjectId));
    }
    for (const std::string& followFrame: listItems(this->testMapSettings.follow.str())) {
        if (static_cast<UnsignedInt>(atoi(followFrame.c_str())) != frame) {
            continue;
        }
        TheMessageStream->appendMessage(GameMessage::MSG_META_TOGGLE_CAMERA_FOLLOW);
        std::cerr << std::format("TEST_MAP follow_key frame={}\n", frame);
    }
}

// -testMapAnimations (TestMap.h).
void TestMapImpl::printAnimations(std::string_view animationNames) const {
    for (const std::string& animationName: listItems(animationNames)) {
        const Int frameCount =
            TheDisplay != nullptr ? TheDisplay->getAnimationFrameCount(AsciiString(animationName.c_str())) : -1;
        std::cerr << std::format("TEST_MAP animation name={} found={} frames={:d}\n",
                                 animationName.c_str(),
                                 frameCount >= 0 ? "yes" : "no",
                                 frameCount);
    }
}
