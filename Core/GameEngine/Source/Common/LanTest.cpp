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

// GeneralsX @feature fnc12 07/12/2026 -lanTest: a LAN game without a window, for tests (see LanTest.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/LanTest.h"

#include "GameNetwork/OnlineRelay.h"

#include "Common/BotRoomName.h"
#include "Common/LanTestSlotSettingParser.h"
#include "Common/BuildAssistant.h"
#include "Common/GameEngine.h"
#include "Common/GlobalData.h"
#include "Common/MessageStream.h"
#include "Common/MultiplayerSettings.h"
#include "Common/OptionPreferences.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/PlayerTemplate.h"
#include "Common/ProcessMemory.h"
#include "Common/TestMap.h"
#include "Common/ThingTemplate.h"
#include "Common/UserPreferences.h"
#include "GameClient/ControlBar.h"
#include "GameClient/MapUtil.h"
#include "GameNetwork/GUIUtil.h"
#include "GameClient/Shell.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/VictoryConditions.h"
#include "GameLogic/Module/ProductionUpdate.h"
#include "GameNetwork/IPEnumeration.h"
#include "GameNetwork/LANAPI.h"
#include "GameNetwork/GameSpy/ThreadUtils.h"
#include "GameNetwork/LANAPICallbacks.h"
#include "GameNetwork/NetworkInterface.h"
#include "GameNetwork/networkutil.h"

#include <string>
#include <string_view>
#include <vector>

#if END_ONLINE_RELAY
// The engine's min and max macros break <chrono> (see OnlineRelay.h).
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#include "end_online/headless_sign_in_plan.h"
#include "end_online/sign_in_flow.h"
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

extern Bool LANbuttonPushed;
extern void StartPressed();
extern void lanUpdateSlotList();
extern void updateGameOptions();

LanTest TheLanTest;

namespace {
    // GeneralsX @feature fnc12 12/12/2026 The bot host's map when -lanTestMap is not given (LanTestSettings::map).
    constexpr std::string_view defaultMap = "straight to hormuz";
    // The refresh token file of the sign-in, as the game's sign-in window keeps it (OnlineConnectDialog).
    constexpr std::string_view signInFileName = "EndOnlineSignIn.json";
    // Without a logic frame for this long the game is stuck: a fixed test fails sooner; a game played to its end
    // waits out the network's player timeout (60 seconds, NetworkPlayerTimeoutTime) of a human who vanished.
    constexpr UnsignedInt fixedGameStallMilliseconds = 60000;
    constexpr UnsignedInt untilOverStallMilliseconds = 180000;

    std::vector<std::string> splitList(std::string_view list, char separator) {
        std::vector<std::string> items;
        while (!list.empty()) {
            const size_t position = list.find(separator);
            items.emplace_back(list.substr(0, position));
            list.remove_prefix(position == std::string_view::npos ? list.size() : position + 1);
        }
        return items;
    }

    // The PlayerTemplate of a faction name: PLAYERTEMPLATE_RANDOM for Random or an unknown name,
    // PLAYERTEMPLATE_OBSERVER for Observer.
    Int playerTemplateIndex(std::string_view name) {
        const AsciiString asciiName(std::string(name).c_str());
        if (asciiName.compareNoCase("Observer") == 0) {
            return PLAYERTEMPLATE_OBSERVER;
        }
        for (Int i = 0; i < ThePlayerTemplateStore->getPlayerTemplateCount(); ++i) {
            const PlayerTemplate* playerTemplate = ThePlayerTemplateStore->getNthPlayerTemplate(i);
            if (playerTemplate != nullptr && playerTemplate->isPlayableSide() &&
                playerTemplate->getName().compareNoCase(asciiName) == 0) {
                return i;
            }
        }
        return PLAYERTEMPLATE_RANDOM;
    }

    SlotState computerSlotState(std::string_view difficulty) {
        if (difficulty == "easy") {
            return SLOT_EASY_AI;
        }
        if (difficulty == "hard") {
            return SLOT_BRUTAL_AI;
        }
        return SLOT_MED_AI;
    }

    std::string playerTemplateName(Int playerTemplate) {
        if (playerTemplate == PLAYERTEMPLATE_OBSERVER) {
            return "Observer";
        }
        const PlayerTemplate* found =
            playerTemplate >= 0 ? ThePlayerTemplateStore->getNthPlayerTemplate(playerTemplate) : nullptr;
        return found != nullptr ? found->getName().str() : "Random";
    }

    // GeneralsX @bugfix fnc12 09/12/2026 Text for the output lines in UTF-8 (player names may be Cyrillic).
    std::string toText(const UnicodeString& text) {
        return WideCharStringToMultiByte(text.str());
    }

    // GeneralsX @bugfix fnc12 09/12/2026 -lanTestName is UTF-8 (a Cyrillic name as the owner's Telegram one), cut to the
    // lobby's name length; empty: "Host" or "Joiner".
    UnicodeString playerName(const AsciiString& utf8Name, LanTestRole role) {
        UnicodeString name;
        if (utf8Name.isEmpty()) {
            name.set(role == LanTestRole::host ? L"Host" : L"Joiner");
        } else {
            name.set(MultiByteToWideCharSingleLine(utf8Name.str()).c_str());
        }
        name.truncateTo(g_lanPlayerNameLength);
        return name;
    }

    // The address the LAN lobby plays on: the one asked for, else as LanLobbyMenuInit picks it (the Options
    // preference or the default, when this machine has it, else the first enumerated address).
    UnsignedInt chooseLocalIP(const AsciiString& wanted) {
        if (wanted.isNotEmpty()) {
            return ResolveIP(wanted);
        }
        OptionPreferences optionPreferences;
        const UnsignedInt preferred =
            optionPreferences.getLANIPAddress() != 0 ? optionPreferences.getLANIPAddress() : TheGlobalData->m_defaultIP;
        IPEnumeration enumeration;
        EnumeratedIP* first = enumeration.getAddresses();
        for (EnumeratedIP* candidate = first; candidate != nullptr; candidate = candidate->getNext()) {
            fprintf(stderr, "LAN_TEST adapter ip=%d.%d.%d.%d\n", PRINTF_IP_AS_4_INTS(candidate->getIP()));
            if (preferred != 0 && candidate->getIP() == preferred) {
                return preferred;
            }
        }
        return first != nullptr ? first->getIP() : 0;
    }
}  // namespace

Bool LanTest::isRequested() const {
    return settings.role != LanTestRole::none;
}

Int LanTest::runHeadless() {
    startTime = timeGetTime();
    // GeneralsX @feature fnc12 13/12/2026 -botRoom names one of the pool's rooms.
    if (!settings.botRoomValid) {
        fprintf(
            stderr,
            "LAN_TEST error: -botRoom takes 1v1, 2v2 or ffa, a dash and easy, medium or hard (1v1-hard), not '%s'\n",
            settings.botRoom.str());
        fflush(stderr);
        return 1;
    }
    // GeneralsX @feature fnc12 07/12/2026 With -onlineServer the game joins the END relay first and plays the LAN
    // game over it (GameNetwork/OnlineRelay.h): its only address is then the virtual one the server gives.
    // GeneralsX @feature fnc12 12/12/2026 -lanTestSignIn plays online too: on -onlineServer's server or the game's own.
    if ((TheOnlineRelay.hasServerOverride() || settings.signIn.isNotEmpty()) && !connectOnline()) {
        return 1;
    }
    if (TheLAN == nullptr) {
        TheLAN = NEW LANAPI();
    }
    // END @feature fnc12 17/12/2026 Another END build's identity in the lobby (-lanTestEndBuild).
    if (settings.endBuild.isNotEmpty()) {
        TheLAN->overrideEndBuild(std::string_view(settings.endBuild.str()));
    }
    const UnsignedInt localIP = chooseLocalIP(settings.localIP);
    TheLAN->init();
    fprintf(stderr, "LAN_TEST end_build identity=%s\n", TheLAN->endBuild().identity().c_str());
    if (localIP == 0 || !TheLAN->SetLocalIP(localIP)) {
        fprintf(stderr, "LAN_TEST error: no network address to play on (%d.%d.%d.%d)\n", PRINTF_IP_AS_4_INTS(localIP));
        fflush(stderr);
        return 1;
    }
    const UnicodeString name = lobbyName();
    const std::string nameText = toText(name);
    TheLAN->RequestSetName(name);
    TheLAN->RequestLocations();
    fprintf(stderr,
            "LAN_TEST lobby role=%s name=%s local_ip=%d.%d.%d.%d\n",
            settings.role == LanTestRole::host ? "host" : "join",
            nameText.c_str(),
            PRINTF_IP_AS_4_INTS(localIP));
    fflush(stderr);

    while (!updateLobby()) {
        if (TheGameEngine->getQuitting()) {
            return 1;
        }
        // GeneralsX @feature fnc12 12/12/2026 A bot host waits for ever (-lanTestTimeout 0), but not on a lost relay.
        if (TheOnlineRelay.hasFailed()) {
            fprintf(stderr, "LAN_TEST error: lost the relay in the lobby: %s\n", TheOnlineRelay.failureText().c_str());
            fflush(stderr);
            return 1;
        }
        if (settings.timeoutSeconds > 0 &&
            timeGetTime() - startTime > static_cast<UnsignedInt>(settings.timeoutSeconds) * 1000u) {
            LANGameInfo* game = TheLAN->GetMyGame();
            fprintf(stderr,
                    "LAN_TEST error: the game did not start in %d seconds (in a game: %s, humans: %d)\n",
                    settings.timeoutSeconds,
                    game != nullptr ? "yes" : "no",
                    game != nullptr ? humanCount(*game) : 0);
            fflush(stderr);
            return 1;
        }
        Sleep(10);
    }
    return printResult(runGame());
}

Bool LanTest::connectOnline() {
    const std::string url = TheOnlineRelay.serverUrl();
    if (settings.signIn.isNotEmpty()) {
        if (!signInOnline(url)) {
            return FALSE;
        }
    } else {
        TheOnlineRelay.connect(url, lobbyName());
    }
    const UnsignedInt connectStartTime = timeGetTime();
    while (TheOnlineRelay.isConnecting()) {
        // The time a person took to confirm a new sign-in does not count.
        if (settings.timeoutSeconds > 0 &&
            timeGetTime() - connectStartTime > static_cast<UnsignedInt>(settings.timeoutSeconds) * 1000u) {
            break;
        }
        TheOnlineRelay.update();
        Sleep(10);
    }
    if (!TheOnlineRelay.isReady()) {
        fprintf(stderr,
                "LAN_TEST error: could not join the relay %s: %s\n",
                url.c_str(),
                TheOnlineRelay.failureText().c_str());
        fflush(stderr);
        return FALSE;
    }
    fprintf(stderr,
            "LAN_TEST online server=%s address=%d.%d.%d.%d version=%s account=%s\n",
            url.c_str(),
            PRINTF_IP_AS_4_INTS(TheOnlineRelay.virtualAddress()),
            TheOnlineRelay.gameVersion().c_str(),
            settings.signIn.isNotEmpty() ? toText(TheOnlineRelay.accountName()).c_str() : "-");
    fflush(stderr);
    return TRUE;
}

// GeneralsX @feature fnc12 12/12/2026 The bot host's sign-in: the game's own SignInFlow on the refresh token file the
// sign-in window keeps, driven without a window (end_online::HeadlessSignInPlan).
Bool LanTest::signInOnline(std::string_view url) {
#if END_ONLINE_RELAY
    const end_online::HeadlessSignInPlan headlessSignInPlan(settings.signIn.str());
    if (!headlessSignInPlan.valid()) {
        fprintf(stderr,
                "LAN_TEST error: -lanTestSignIn takes stored, telegram, apple or google, not '%s'\n",
                settings.signIn.str());
        fflush(stderr);
        return FALSE;
    }
    std::string storePath = TheGlobalData->getPath_UserData().str();
    storePath.append(signInFileName);
    end_online::SignInFlow signInFlow;
    signInFlow.start(url, storePath);
    Bool linksShown = FALSE;
    while (!TheGameEngine->getQuitting()) {
        signInFlow.update();
        switch (headlessSignInPlan.next(signInFlow.state(), signInFlow.availableProviders(), linksShown)) {
            case end_online::HeadlessSignInAction::wait:
                break;
            case end_online::HeadlessSignInAction::startTelegram:
                signInFlow.startTelegram();
                break;
            case end_online::HeadlessSignInAction::startBrowser:
                signInFlow.startBrowser(headlessSignInPlan.provider());
                break;
            case end_online::HeadlessSignInAction::showLinks: {
                linksShown = TRUE;
                fprintf(
                    stderr,
                    "LAN_TEST sign_in waiting provider=%s: open a link below and confirm; the bot polls the server\n",
                    signInFlow.provider().c_str());
                if (signInFlow.provider() == "telegram") {
                    fprintf(stderr,
                            "LAN_TEST sign_in open=%s (Telegram, any device)\n",
                            signInFlow.telegramWebLink().c_str());
                    fprintf(stderr,
                            "LAN_TEST sign_in open=%s (the Telegram app on this machine)\n",
                            signInFlow.telegramAppLink().c_str());
                }
                const std::string browserLink = signInFlow.browserLink();
                if (!browserLink.empty()) {
                    fprintf(stderr,
                            "LAN_TEST sign_in open=%s (a browser%s)\n",
                            browserLink.c_str(),
                            signInFlow.provider() == "telegram" ? " on this machine" : ", any device");
                }
                fflush(stderr);
                break;
            }
            case end_online::HeadlessSignInAction::connect:
                fprintf(stderr,
                        "LAN_TEST sign_in account=%s store=%s\n",
                        signInFlow.displayName().c_str(),
                        storePath.c_str());
                fflush(stderr);
                TheOnlineRelay.connectSignedIn(url, signInFlow.accessToken(), signInFlow.displayName());
                return TRUE;
            case end_online::HeadlessSignInAction::failNoStoredSignIn:
                fprintf(stderr,
                        "LAN_TEST error: no stored sign-in the server %.*s takes in %s; sign in once with "
                        "-lanTestSignIn telegram "
                        "(or apple, google)\n",
                        static_cast<int>(url.size()),
                        url.data(),
                        storePath.c_str());
                fflush(stderr);
                return FALSE;
            case end_online::HeadlessSignInAction::failProviderNotOffered:
                fprintf(stderr,
                        "LAN_TEST error: the server %.*s does not offer the sign-in with %s\n",
                        static_cast<int>(url.size()),
                        url.data(),
                        headlessSignInPlan.provider().c_str());
                fflush(stderr);
                return FALSE;
            case end_online::HeadlessSignInAction::failSignIn:
                fprintf(stderr, "LAN_TEST error: the sign-in failed: %s\n", signInFlow.failureText().c_str());
                fflush(stderr);
                return FALSE;
        }
        Sleep(10);
    }
    return FALSE;
#else
    (void)url;
    fprintf(stderr, "LAN_TEST error: this build cannot play online (no relay), so -lanTestSignIn cannot sign in\n");
    fflush(stderr);
    return FALSE;
#endif
}

const MapMetaData* LanTest::findHostedMap(AsciiString& mapKey) const {
    TheMapCache->updateCache();
    // Without -lanTestMap: the Hormuz map, else the first map with a start position for every player but observers.
    const Int neededPlayers = static_cast<Int>(
        LanTestSlotSettingParser().seats(settings.players, settings.ai.str(), settings.slots.str()).size());
    AsciiString requested = settings.map;
    requested.toLower();
    std::vector<std::string_view> wantedTexts;
    if (requested.isNotEmpty()) {
        wantedTexts.push_back(requested.str());
    } else {
        wantedTexts.push_back(defaultMap);
        wantedTexts.push_back(std::string_view());
    }
    for (const std::string_view wanted: wantedTexts) {
        for (MapCache::iterator it = TheMapCache->begin(); it != TheMapCache->end(); ++it) {
            AsciiString key = it->first;
            key.toLower();
            if (!it->second.m_isMultiplayer || std::string_view(key.str()).find(wanted) == std::string_view::npos) {
                continue;
            }
            if (wanted.empty() && it->second.m_numPlayers < neededPlayers) {
                continue;
            }
            mapKey = it->first;
            return &it->second;
        }
    }
    return nullptr;
}

UnicodeString LanTest::lobbyName() const {
    if (settings.name.isEmpty() && settings.role == LanTestRole::host && settings.signIn.isNotEmpty()) {
        // GeneralsX @feature fnc12 13/12/2026 "[BOT] 1v1 Hard AI": the lobby lists a dedicated host's room by its
        // title (LANGameInfo::getListedName); the name shows where a player's name must.
        const std::vector<BotRoomSeat> seats =
            LanTestSlotSettingParser().seats(settings.players, settings.ai.str(), settings.slots.str());
        const std::string botName = BotRoomName().hostName(seats, static_cast<std::size_t>(g_lanPlayerNameLength));
        return playerName(AsciiString(botName.c_str()), settings.role);
    }
    return playerName(settings.name, settings.role);
}

Bool LanTest::updateLobby() {
    TheLAN->update();
    updateLobbyRequests();
    return updateHeadlessGameOptions();
}

void LanTest::updateLobbyRequests() {
    const UnsignedInt now = timeGetTime();
    if (settings.role == LanTestRole::host && !gameCreated) {
        gameCreated = TRUE;
        TheLAN->RequestGameCreate(UnicodeString::TheEmptyString, FALSE);
    }
    if (settings.role == LanTestRole::join && !gameJoined && TheLAN->GetMyGame() == nullptr &&
        now - lastRequestTime > 2000) {
        lastRequestTime = now;
        if (settings.joinIP.isNotEmpty()) {
            TheLAN->RequestGameJoinDirectConnect(ResolveIP(settings.joinIP));
        } else {
            TheLAN->RequestLocations();
            LANGameInfo* found = TheLAN->LookupGameByListOffset(0);
            if (found != nullptr) {
                // GeneralsX @feature fnc12 13/12/2026 What the lobby's game list shows for it (LANDisplayGameList).
                if (!lobbyGamePrinted) {
                    lobbyGamePrinted = TRUE;
                    // The real lobby's maps are known since the main menu (MainMenuInit updates the map cache).
                    TheMapCache->updateCache();
                    fprintf(stderr,
                            "LAN_TEST lobby_game listed=%s dedicated_host=%s\n",
                            toText(found->getListedName()).c_str(),
                            found->hasDedicatedHost() ? "yes" : "no");
                    fflush(stderr);
                }
                TheLAN->RequestGameJoin(found);
            }
        }
    }
}

Bool LanTest::updateHeadlessGameOptions() {
    // The lobby pushed the game options menu (OnGameCreate, OnGameJoin). Headless there are no windows, so
    // what LanGameOptionsMenuInit does to the game is done here.
    LANGameInfo* game = TheLAN->GetMyGame();
    if (LANbuttonPushed) {
        LANbuttonPushed = FALSE;
        if (game == nullptr || game->isGameInProgress()) {
            fprintf(stderr, "LAN_TEST error: the lobby left the game\n");
            fflush(stderr);
            TheGameEngine->setQuitting(TRUE);
            return FALSE;
        }
        TheMapCache->updateCache();
        if (TheLAN->AmIHost()) {
            setUpHostedGame(*game);
        } else {
            gameJoined = TRUE;
            game->setMapCRC(game->getMapCRC());  // the menu forces a check whether this player has the map
            game->setMapSize(game->getMapSize());
            TheLAN->RequestHasMap();
            fprintf(stderr,
                    "LAN_TEST joined game slot=%d host_ip=%d.%d.%d.%d\n",
                    game->getLocalSlotNum(),
                    PRINTF_IP_AS_4_INTS(game->getIP(0)));
            fflush(stderr);
        }
    }
    if (TheNetwork != nullptr) {
        if (game != nullptr) {
            printGameStart(*game);
        }
        return TRUE;
    }
    if (game != nullptr && !game->isGameInProgress()) {
        if (TheLAN->AmIHost()) {
            updateHost(*game);
        } else if (gameJoined) {
            updateJoiner(*game);
        }
    }
    return FALSE;
}

void LanTest::setUpHostedGame(LANGameInfo& game) {
    // LanGameOptionsMenuInit for the host, then the map of -lanTestMap as the map select menu's OK button sets it.
    LANPreferences preferences;
    LANGameSlot* hostSlot = game.getLANSlot(0);
    hostSlot->setColor(preferences.getPreferredColor());
    hostSlot->setPlayerTemplate(preferences.getPreferredFaction());
    hostSlot->setNATBehavior(FirewallHelperClass::FIREWALL_TYPE_SIMPLE);
    // GeneralsX @feature fnc12 13/12/2026 A dedicated host observes and nobody sees it (GameInfo::hasDedicatedHost);
    // set before the map, whose slots it does not count.
    game.setDedicatedHost(settings.dedicatedHost);
    if (settings.dedicatedHost) {
        hostSlot->setPlayerTemplate(PLAYERTEMPLATE_OBSERVER);
        hostSlot->setColor(-1);
        hostSlot->setStartPos(-1);
        hostSlot->setTeamNumber(-1);
    }
    game.setStartingCash(preferences.getStartingCash());
    game.setSuperweaponRestriction(preferences.getSuperweaponRestricted() ? 1 : 0);
    if (settings.seed != 0) {
        game.setSeed(settings.seed);
    }

    AsciiString mapKey;
    const MapMetaData* mapMetaData = findHostedMap(mapKey);
    if (mapMetaData == nullptr) {
        fprintf(stderr,
                "LAN_TEST error: no multiplayer map whose path contains '%s'\n",
                settings.map.isNotEmpty() ? settings.map.str() : "(none: no Hormuz map and none for all the players)");
        fflush(stderr);
        TheGameEngine->setQuitting(TRUE);
        return;
    }
    game.setMap(mapKey);
    hostSlot->setMapAvailability(true);
    game.setMapCRC(mapMetaData->m_CRC);
    game.setMapSize(mapMetaData->m_filesize);
    game.resetStartSpots();
    game.adjustSlotsForMap();

    // The computer players take the slots after the humans.
    const std::vector<std::string> computers = splitList(settings.ai.str(), ';');
    for (size_t i = 0; i < computers.size(); ++i) {
        const Int slotIndex = settings.players + static_cast<Int>(i);
        LANGameSlot* slot = slotIndex < MAX_SLOTS ? game.getLANSlot(slotIndex) : nullptr;
        if (slot == nullptr || !slot->isOpen()) {
            fprintf(stderr, "LAN_TEST error: no open slot %d for computer player %u\n", slotIndex, unsigned(i + 1));
            continue;
        }
        slot->setState(computerSlotState(computers.at(i)));
    }
    // GeneralsX @feature fnc12 13/12/2026 A dedicated host's room has exactly its seats: the slots the map leaves open
    // beyond them are closed, so the lobby lists "1v1" and not a free-for-all of open slots, and nobody else joins.
    if (settings.dedicatedHost) {
        for (Int slotIndex = settings.players + static_cast<Int>(computers.size()); slotIndex < MAX_SLOTS;
             ++slotIndex) {
            LANGameSlot* slot = game.getLANSlot(slotIndex);
            if (slot != nullptr && slot->isOpen()) {
                slot->setState(SLOT_CLOSED);
            }
        }
    }
    // GeneralsX @feature fnc12 12/12/2026 The host's own slot (an observing bot host) and the computers' are set
    // before anybody joins, so a joiner's acceptance is not taken back for them later.
    if (settings.slots.isNotEmpty()) {
        applySlotSettings(game);
    }
    TheLAN->RequestGameOptions(GenerateGameOptionsString(), true);
    TheLAN->RequestGameAnnounce();
    fprintf(stderr,
            "LAN_TEST hosting map='%s' players=%d computers=%u map_crc=%08X map_size=%u contents_mask=%02X seed=%d\n",
            mapKey.str(),
            mapMetaData->m_numPlayers,
            unsigned(computers.size()),
            mapMetaData->m_CRC,
            mapMetaData->m_filesize,
            game.getMapContentsMask(),
            game.getSeed());
    fflush(stderr);
    printMemory("lobby");
}

Int LanTest::humanCount(const LANGameInfo& game) const {
    Int humans = 0;
    for (Int i = 0; i < MAX_SLOTS; ++i) {
        const GameSlot* slot = game.getConstSlot(i);
        if (slot != nullptr && slot->isHuman()) {
            ++humans;
        }
    }
    return humans;
}

void LanTest::applySlotSettings(LANGameInfo& game) {
    // GeneralsX @feature fnc12 13/12/2026 A field left empty is not set (LanTestSlotSetting): "::1" puts a human on
    // team 1 and leaves the army, the color and the start to the human.
    const std::vector<LanTestSlotSetting> slotSettings = LanTestSlotSettingParser().parseList(settings.slots.str());
    for (size_t i = 0; i < slotSettings.size() && i < MAX_SLOTS; ++i) {
        LANGameSlot* slot = game.getLANSlot(static_cast<Int>(i));
        if (slot == nullptr || !slot->isOccupied()) {
            continue;
        }
        const LanTestSlotSetting& slotSetting = slotSettings.at(i);
        if (slotSetting.isObserver()) {
            slot->setPlayerTemplate(PLAYERTEMPLATE_OBSERVER);
            slot->setColor(-1);
            slot->setStartPos(-1);
            slot->setTeamNumber(-1);
            continue;
        }
        if (slotSetting.faction.has_value()) {
            slot->setPlayerTemplate(playerTemplateIndex(*slotSetting.faction));
            slot->setColor(static_cast<Int>(i));
            slot->setStartPos(-1);
            slot->setTeamNumber(-1);
        }
        if (slotSetting.startPosition.has_value()) {
            slot->setStartPos(*slotSetting.startPosition);
        }
        if (slotSetting.team.has_value()) {
            slot->setTeamNumber(*slotSetting.team);
        }
    }
    game.resetAccepted();
    TheLAN->RequestGameOptions(GenerateGameOptionsString(), true);
    slotsApplied = TRUE;
}

Bool LanTest::slotSettingsApplied(const LANGameInfo& game) const {
    if (!slotsApplied) {
        return settings.slots.isEmpty();
    }
    const std::vector<LanTestSlotSetting> slotSettings = LanTestSlotSettingParser().parseList(settings.slots.str());
    for (size_t i = 0; i < slotSettings.size() && i < MAX_SLOTS; ++i) {
        const GameSlot* slot = game.getConstSlot(static_cast<Int>(i));
        if (slot == nullptr || !slot->isOccupied()) {
            continue;
        }
        const LanTestSlotSetting& slotSetting = slotSettings.at(i);
        if (slotSetting.isObserver()) {
            if (slot->getPlayerTemplate() != PLAYERTEMPLATE_OBSERVER) {
                return FALSE;
            }
            continue;
        }
        if (slotSetting.faction.has_value() && slot->getPlayerTemplate() != playerTemplateIndex(*slotSetting.faction)) {
            return FALSE;
        }
        if (slotSetting.startPosition.has_value() && slot->getStartPos() != *slotSetting.startPosition) {
            return FALSE;
        }
        if (slotSetting.team.has_value() && slot->getTeamNumber() != *slotSetting.team) {
            return FALSE;
        }
    }
    return TRUE;
}

void LanTest::updateHost(LANGameInfo& game) {
    const UnsignedInt now = timeGetTime();
    if (humanCount(game) < settings.players) {
        allJoinedTime = 0;
        return;
    }
    // The joiners send their own faction and color once they are in: let those arrive first.
    if (allJoinedTime == 0) {
        allJoinedTime = now;
    }
    if (now - allJoinedTime < 2000 || (startPressedTime != 0 && now - startPressedTime < 10000)) {
        return;
    }
    if (!slotSettingsApplied(game)) {
        applySlotSettings(game);
        return;
    }
    // The Start button, once every joiner has accepted the options.
    for (Int i = 1; i < MAX_SLOTS; ++i) {
        const GameSlot* slot = game.getConstSlot(i);
        if (slot != nullptr && slot->isHuman() && !slot->isAccepted()) {
            return;
        }
    }
    startPressedTime = now;
    hadMapBeforeStart = TRUE;
    fprintf(stderr, "LAN_TEST start pressed countdown=%d\n", TheMultiplayerSettings->getStartCountdownTimerSeconds());
    fflush(stderr);
    StartPressed();
}

void LanTest::updateJoiner(LANGameInfo& game) {
    const Int localSlotIndex = game.getLocalSlotNum();
    const GameSlot* localSlot = localSlotIndex >= 0 ? game.getConstSlot(localSlotIndex) : nullptr;
    if (localSlot == nullptr) {
        return;
    }
    hadMapBeforeStart = localSlot->hasMap();
    // The Accept button, pressed again whenever the host's new options took the acceptance back.
    const UnsignedInt now = timeGetTime();
    if (!localSlot->isAccepted() && game.getMapCRC() != 0 && now - lastAcceptTime > 1000) {
        lastAcceptTime = now;
        TheLAN->RequestAccept();
    }
}

void LanTest::printGameStart(const LANGameInfo& game) {
    for (Int i = 0; i < MAX_SLOTS; ++i) {
        const GameSlot* slot = game.getConstSlot(i);
        if (slot == nullptr || !slot->isOccupied()) {
            continue;
        }
        // GeneralsX @feature fnc12 13/12/2026 shown=no: the slot of a dedicated host, left out of every list of players.
        fprintf(stderr,
                "LAN_TEST slot index=%d kind=%s name=%s ip=%d.%d.%d.%d faction=%s start=%d team=%d color=%d has_map=%s "
                "local=%s shown=%s\n",
                i,
                slot->isHuman() ? "human" : "computer",
                toText(slot->getName()).c_str(),
                PRINTF_IP_AS_4_INTS(slot->getIP()),
                playerTemplateName(slot->getPlayerTemplate()).c_str(),
                slot->getStartPos() + 1,
                slot->getTeamNumber() + 1,
                slot->getColor(),
                slot->hasMap() ? "yes" : "no",
                i == game.getLocalSlotNum() ? "yes" : "no",
                game.isDedicatedHostSlot(i) ? "no" : "yes");
    }
    fprintf(stderr,
            "LAN_TEST room listed=%s dedicated_host=%s\n",
            toText(game.getListedName()).c_str(),
            game.hasDedicatedHost() ? "yes" : "no");
    // GeneralsX @feature fnc12 13/12/2026 The match's game report to the relay (OnlineRelay::reportGame).
    if (!TheOnlineRelay.lastGameReport().empty()) {
        fprintf(stderr, "LAN_TEST online_report %s\n", TheOnlineRelay.lastGameReport().c_str());
    }
    TheMapCache->updateCache();
    const MapMetaData* mapMetaData = TheMapCache->findMap(game.getMap());
    fprintf(stderr,
            "LAN_TEST map name='%s' file='%s' transferred=%s found=%s map_crc=%08X map_size=%u contents_mask=%02X "
            "seed=%d\n",
            game.getMap().str(),
            mapMetaData != nullptr ? mapMetaData->m_fileName.str() : "-",
            hadMapBeforeStart ? "no" : "yes",
            mapMetaData != nullptr ? "yes" : "no",
            game.getMapCRC(),
            game.getMapSize(),
            game.getMapContentsMask(),
            game.getSeed());
    fflush(stderr);
}

Bool LanTest::runGame() {
    gameStartTime = timeGetTime();
    lastProgressTime = gameStartTime;
    LanTestProgress progress = LanTestProgress::running;
    while (progress == LanTestProgress::running && !TheGameEngine->getQuitting()) {
        const UnsignedInt before = timeGetTime();
        const Bool ranFrame = TheGameEngine->updateHeadlessNetworkGame();
        progress = observeGame();
        // GeneralsX @feature fnc12 07/12/2026 Time spent waiting for other players' commands (printNetwork).
        if (loaded && endTime == 0 && TheNetwork != nullptr && TheNetwork->isStalling()) {
            stalledMilliseconds += timeGetTime() - before + (ranFrame ? 0u : 1u);
        }
        if (!ranFrame) {
            Sleep(1);
        }
    }
    return progress == LanTestProgress::finished;
}

LanTestProgress LanTest::observeGame() {
    // GeneralsX @feature fnc12 12/12/2026 -lanTestFrames 0: the game is played until one side has won.
    const Bool untilGameOver = settings.frames <= 0;
    const UnsignedInt frames = untilGameOver ? 0u : static_cast<UnsignedInt>(settings.frames);
    const UnsignedInt interval = settings.crcInterval > 0 ? static_cast<UnsignedInt>(settings.crcInterval) : 100u;
    const UnsignedInt now = timeGetTime();
    const UnsignedInt frame = TheGameLogic->getFrame();
    if (!loaded && TheGameLogic->isInGame() && !TheGameLogic->isInShellGame() && frame >= 1) {
        loaded = TRUE;
        loadedTime = now;
        TestMap::printEndMap();
        fprintf(stderr,
                "LAN_TEST loaded frame=%u mode=%d players=%d run_ahead=%u frame_rate=%u\n",
                frame,
                Int(TheGameLogic->getGameMode()),
                ThePlayerList != nullptr ? ThePlayerList->getPlayerCount() : 0,
                TheNetwork != nullptr ? TheNetwork->getRunAhead() : 0u,
                TheNetwork != nullptr ? TheNetwork->getFrameRate() : 0u);
        fflush(stderr);
        printMemory("loaded");
    }
    if (loaded && frame != printedFrame && (untilGameOver || frame <= frames) &&
        (frame % interval == 0 || (!untilGameOver && frame == frames))) {
        printedFrame = frame;
        fprintf(stderr, "LAN_TEST crc frame=%u crc=%08X\n", frame, TheGameLogic->getCRC(CRC_RECALC));
        fflush(stderr);
    }
    if (TheNetwork != nullptr && TheNetwork->sawCRCMismatch() && !sawCRCMismatch) {
        sawCRCMismatch = TRUE;
        mismatchFrame = frame;
        fprintf(stderr, "LAN_TEST mismatch frame=%u (the players' logic CRCs differ)\n", frame);
        fflush(stderr);
    }
    if (frame != lastFrame) {
        lastFrame = frame;
        lastProgressTime = now;
        if (loaded && settings.bot && (untilGameOver || frame < frames)) {
            sendBotOrders(frame);
        }
    }
    if (loaded && endTime == 0 &&
        (untilGameOver ? (updateGameOver(frame) || updateNoHumansLeft(frame)) : frame >= frames)) {
        endTime = now;
    }
    // GeneralsX @feature fnc12 12/12/2026 -lanTestSurrender: as the quit menu's Surrender, once the frames are played;
    // the network still runs a few seconds below, so the others get it.
    if (settings.surrender && !surrendered && endTime != 0 && !untilGameOver) {
        surrendered = TRUE;
        GameMessage* message = TheMessageStream->appendMessage(GameMessage::MSG_SELF_DESTRUCT);
        message->appendBooleanArgument(TRUE);
        fprintf(stderr, "LAN_TEST surrender frame=%u\n", frame);
        fflush(stderr);
    }
    // After the last frame the network goes on a little, so the other players get this player's last commands.
    if (endTime != 0 && now - endTime > 5000) {
        return LanTestProgress::finished;
    }
    if (loaded && !TheGameLogic->isInGame()) {
        fprintf(stderr, "LAN_TEST error: the game ended at frame %u\n", frame);
        fflush(stderr);
        return LanTestProgress::failed;
    }
    if (now - lastProgressTime > (untilGameOver ? untilOverStallMilliseconds : fixedGameStallMilliseconds)) {
        fprintf(stderr,
                "LAN_TEST error: no logic frame for %u seconds at frame %u (loaded: %s, stalling: %s)\n",
                (untilGameOver ? untilOverStallMilliseconds : fixedGameStallMilliseconds) / 1000u,
                frame,
                loaded ? "yes" : "no",
                TheNetwork != nullptr && TheNetwork->isStalling() ? "yes" : "no");
        fflush(stderr);
        return LanTestProgress::failed;
    }
    return LanTestProgress::running;
}

Bool LanTest::updateGameOver(UnsignedInt frame) {
    if (gameOver) {
        return TRUE;
    }
    if (TheVictoryConditions == nullptr || ThePlayerList == nullptr || TheVictoryConditions->getEndFrame() == 0) {
        return FALSE;
    }
    gameOver = TRUE;
    std::string winners;
    for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i) {
        Player* player = ThePlayerList->getNthPlayer(i);
        if (player == nullptr || player->getPlayerTemplate() == nullptr || player->isPlayerObserver() ||
            !TheVictoryConditions->hasAchievedVictory(player)) {
            continue;
        }
        if (!winners.empty()) {
            winners.push_back(',');
        }
        winners.append(toText(player->getPlayerDisplayName()));
    }
    fprintf(stderr,
            "LAN_TEST game_over frame=%u end_frame=%u winners=%s\n",
            frame,
            TheVictoryConditions->getEndFrame(),
            winners.empty() ? "-" : winners.c_str());
    fflush(stderr);
    return TRUE;
}

Bool LanTest::updateNoHumansLeft(UnsignedInt frame) {
    if (noHumansLeft) {
        return TRUE;
    }
    if (TheGameInfo == nullptr || TheNetwork == nullptr || ThePlayerList == nullptr ||
        TheVictoryConditions == nullptr) {
        return FALSE;
    }
    Int humans = 0;
    Int disconnected = 0;
    Int defeated = 0;
    for (Int slotIndex = 0; slotIndex < MAX_SLOTS; ++slotIndex) {
        const GameSlot* slot = TheGameInfo->getConstSlot(slotIndex);
        if (slot == nullptr || !slot->isHuman() || TheGameInfo->isDedicatedHostSlot(slotIndex)) {
            continue;
        }
        Player* player = ThePlayerList->getPlayerFromSlotIndex(slotIndex);
        // An observer is nobody's player: watching keeps no game going.
        if (player == nullptr || player->isPlayerObserver()) {
            continue;
        }
        ++humans;
        if (!TheNetwork->isPlayerConnected(slotIndex)) {
            ++disconnected;
        } else if (TheVictoryConditions->hasSinglePlayerBeenDefeated(player)) {
            ++defeated;
        }
    }
    if (humans == 0 || disconnected + defeated < humans) {
        return FALSE;
    }
    noHumansLeft = TRUE;
    fprintf(stderr,
            "LAN_TEST game_end reason=no_humans frame=%u humans=%d disconnected=%d defeated=%d\n",
            frame,
            humans,
            disconnected,
            defeated);
    fflush(stderr);
    return TRUE;
}

Int LanTest::printResult(Bool ranAllFrames) const {
    const Bool ok = ranAllFrames && !sawCRCMismatch;
    printNetwork();
    printMemory("end");
    printPlayers();
    printCounts();
    const UnsignedInt seconds = (timeGetTime() - startTime) / 1000u;
    fprintf(stderr,
            "LAN_TEST %s frames=%u mismatch=%s mismatch_frame=%u seconds=%u\n",
            ok ? "ok" : "error",
            TheGameLogic->getFrame(),
            sawCRCMismatch ? "yes" : "no",
            mismatchFrame,
            seconds);
    fflush(stderr);
    return ok ? 0 : 1;
}

void LanTest::printMemory(std::string_view when) const {
    const ProcessMemory processMemory;
    fprintf(stderr,
            "LAN_TEST memory when=%.*s slim=%s resident_mb=%d peak_mb=%d\n",
            static_cast<int>(when.size()),
            when.data(),
            TheGlobalData->isHeadlessSlim() ? "yes" : "no",
            processMemory.residentMegabytes(),
            processMemory.peakResidentMegabytes());
    fflush(stderr);
}

// GeneralsX @feature fnc12 07/12/2026 How the network coped: the run-ahead and frame rate it settled on, how long
// the frames took, and the round trip to the END relay when it played online.
void LanTest::printNetwork() const {
    // From the first frame to the last of the test (the frames after it and the map load are not counted).
    const UnsignedInt playedMilliseconds = loadedTime != 0 ? (endTime != 0 ? endTime : timeGetTime()) - loadedTime : 0u;
    UnsignedInt frame = TheGameLogic->getFrame();
    if (settings.frames > 0 && frame > static_cast<UnsignedInt>(settings.frames)) {
        frame = static_cast<UnsignedInt>(settings.frames);
    }
    const Real framesPerSecond = playedMilliseconds > 0 ? frame * 1000.0f / playedMilliseconds : 0.0f;
    const std::optional<std::chrono::milliseconds> roundTrip = TheOnlineRelay.roundTrip();
    fprintf(stderr,
            "LAN_TEST network run_ahead=%u frame_rate=%u frames_per_second=%.1f stalled_milliseconds=%u latency_ms=%d "
            "relay_round_trip_ms=%d\n",
            TheNetwork != nullptr ? TheNetwork->getRunAhead() : 0u,
            TheNetwork != nullptr ? TheNetwork->getFrameRate() : 0u,
            framesPerSecond,
            stalledMilliseconds,
            TheNetwork != nullptr ? static_cast<Int>(TheNetwork->getAverageLatency() * 1000.0f) : -1,
            roundTrip ? static_cast<Int>(roundTrip->count()) : -1);
    fflush(stderr);
}

void LanTest::updateWindowed() {
    if (!isRequested() || TheGlobalData->m_headless || windowedDone) {
        return;
    }
    if (TheNetwork == nullptr &&
        (TheGameLogic == nullptr || !TheGameLogic->isInGame() || TheGameLogic->isInShellGame())) {
        // The lobby, as a player clicks through it: the LAN lobby menu (it makes TheLAN and picks the address),
        // then Host or the first game in the list, the options menu's own init, and the Start / Accept button.
        if (TheShell == nullptr || TheShell->top() == nullptr) {
            return;
        }
        if (TheLAN == nullptr) {
            if (!lobbyOpened) {
                lobbyOpened = TRUE;
                startTime = timeGetTime();
                TheShell->push("Menus/LanLobbyMenu.wnd");
            }
            return;
        }
        if (!nameSet) {
            nameSet = TRUE;
            if (settings.localIP.isNotEmpty()) {
                TheLAN->SetLocalIP(ResolveIP(settings.localIP));
            }
            if (settings.name.isNotEmpty()) {
                TheLAN->RequestSetName(playerName(settings.name, settings.role));
            }
            fprintf(stderr,
                    "LAN_TEST lobby role=%s name=%s local_ip=%d.%d.%d.%d windowed=yes\n",
                    settings.role == LanTestRole::host ? "host" : "join",
                    settings.name.str(),
                    PRINTF_IP_AS_4_INTS(TheLAN->GetLocalIP()));
            fflush(stderr);
        }
        updateLobbyRequests();
        LANGameInfo* game = TheLAN->GetMyGame();
        // The options menu's init has run once LANbuttonPushed is back to FALSE.
        if (game == nullptr || game->isGameInProgress() || LANbuttonPushed || TheShell->top() == nullptr) {
            return;
        }
        if (TheLAN->AmIHost()) {
            if (!hostSetUp) {
                hostSetUp = TRUE;
                setUpHostedGame(*game);
                lanUpdateSlotList();
                updateGameOptions();
            }
            updateHost(*game);
        } else {
            if (!gameJoined) {
                gameJoined = TRUE;
                fprintf(stderr,
                        "LAN_TEST joined game slot=%d host_ip=%d.%d.%d.%d\n",
                        game->getLocalSlotNum(),
                        PRINTF_IP_AS_4_INTS(game->getIP(0)));
                fflush(stderr);
            }
            updateJoiner(*game);
        }
        return;
    }
    if (!gameStartPrinted) {
        gameStartPrinted = TRUE;
        gameStartTime = timeGetTime();
        lastProgressTime = gameStartTime;
        if (TheLAN != nullptr && TheLAN->GetMyGame() != nullptr) {
            printGameStart(*TheLAN->GetMyGame());
        }
    }
    const LanTestProgress progress = observeGame();
    if (progress != LanTestProgress::running) {
        windowedDone = TRUE;
        printResult(progress == LanTestProgress::finished);
        if (settings.quitWhenDone) {
            TheGameEngine->setQuitting(TRUE);
        }
    }
}

// The local player's orders, sent as clicks are (through the message stream, so over the network to every player):
// each producer without a queue gets the first unit it can make, every 90 frames; the army attack-moves to the
// nearest enemy structure every 900 frames (the dozers too: what the command center makes).
void LanTest::sendBotOrders(UnsignedInt frame) {
    Player* localPlayer = ThePlayerList != nullptr ? ThePlayerList->getLocalPlayer() : nullptr;
    if (localPlayer == nullptr || TheControlBar == nullptr || TheBuildAssistant == nullptr) {
        return;
    }
    if (frame % 90 == 45) {
        Int queued = 0;
        for (Object* object = TheGameLogic->getFirstObject(); object != nullptr; object = object->getNextObject()) {
            ProductionUpdateInterface* production = object->getProductionUpdateInterface();
            if (object->getControllingPlayer() != localPlayer || production == nullptr ||
                production->getProductionCount() != 0 || object->isEffectivelyDead() ||
                object->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION)) {
                continue;
            }
            const CommandSet* commandSet = TheControlBar->findCommandSet(object->getCommandSetString());
            for (Int i = 0; commandSet != nullptr && i < MAX_COMMANDS_PER_SET; ++i) {
                const CommandButton* button = commandSet->getCommandButton(i);
                const ThingTemplate* unit = button != nullptr && button->getCommandType() == GUI_COMMAND_UNIT_BUILD
                                                ? button->getThingTemplate()
                                                : nullptr;
                if (unit == nullptr || TheBuildAssistant->canMakeUnit(object, unit) != CANMAKE_OK) {
                    continue;
                }
                GameMessage* selection =
                    TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
                selection->appendBooleanArgument(TRUE);
                selection->appendObjectIDArgument(object->getID());
                GameMessage* message = TheMessageStream->appendMessage(GameMessage::MSG_QUEUE_UNIT_CREATE);
                message->appendIntegerArgument(unit->getTemplateID());
                message->appendIntegerArgument(production->requestUniqueUnitID());
                ++queued;
                break;
            }
        }
        if (queued > 0) {
            fprintf(stderr, "LAN_TEST bot frame=%u queued=%d\n", frame, queued);
            fflush(stderr);
        }
    }
    if (frame % 900 == 600) {
        std::vector<ObjectID> army;
        const Object* first = nullptr;
        for (Object* object = TheGameLogic->getFirstObject(); object != nullptr; object = object->getNextObject()) {
            if (object->getControllingPlayer() != localPlayer || object->getAIUpdateInterface() == nullptr ||
                object->isEffectivelyDead() || object->isKindOf(KINDOF_STRUCTURE) ||
                object->isKindOf(KINDOF_HARVESTER) || object->getContainedBy() != nullptr) {
                continue;
            }
            army.push_back(object->getID());
            if (first == nullptr) {
                first = object;
            }
        }
        const Object* target = nullptr;
        Real targetDistance = 0.0f;
        for (Object* object = TheGameLogic->getFirstObject(); first != nullptr && object != nullptr;
             object = object->getNextObject()) {
            if (!object->isKindOf(KINDOF_STRUCTURE) || object->isEffectivelyDead() ||
                first->getRelationship(object) != ENEMIES) {
                continue;
            }
            const Real dx = object->getPosition()->x - first->getPosition()->x;
            const Real dy = object->getPosition()->y - first->getPosition()->y;
            const Real distance = dx * dx + dy * dy;
            if (target == nullptr || distance < targetDistance) {
                target = object;
                targetDistance = distance;
            }
        }
        if (target == nullptr) {
            return;
        }
        GameMessage* selection = TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
        selection->appendBooleanArgument(TRUE);
        for (const ObjectID id: army) {
            selection->appendObjectIDArgument(id);
        }
        GameMessage* message = TheMessageStream->appendMessage(GameMessage::MSG_DO_ATTACKMOVETO);
        message->appendLocationArgument(*target->getPosition());
        fprintf(stderr,
                "LAN_TEST bot frame=%u attack_move=%u target=%s\n",
                frame,
                unsigned(army.size()),
                target->getTemplate()->getName().str());
        fflush(stderr);
    }
}

void LanTest::printPlayers() const {
    if (ThePlayerList == nullptr) {
        return;
    }
    for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i) {
        Player* player = ThePlayerList->getNthPlayer(i);
        if (player == nullptr || player->getPlayerTemplate() == nullptr) {
            continue;
        }
        Int objects = 0;
        for (Object* object = TheGameLogic->getFirstObject(); object != nullptr; object = object->getNextObject()) {
            if (object->getControllingPlayer() == player) {
                ++objects;
            }
        }
        fprintf(stderr,
                "LAN_TEST player index=%d name=%s side=%s money=%u objects=%d local=%s\n",
                i,
                toText(player->getPlayerDisplayName()).c_str(),
                player->getSide().str(),
                player->getMoney() != nullptr ? player->getMoney()->countMoney() : 0u,
                objects,
                player == ThePlayerList->getLocalPlayer() ? "yes" : "no");
    }
    fflush(stderr);
}

void LanTest::printCounts() const {
    if (settings.count.isEmpty() || ThePlayerList == nullptr) {
        return;
    }
    for (const std::string& prefix: splitList(settings.count.str(), ';')) {
        for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i) {
            Player* player = ThePlayerList->getNthPlayer(i);
            Int count = 0;
            for (Object* object = TheGameLogic->getFirstObject(); object != nullptr; object = object->getNextObject()) {
                if (object->getControllingPlayer() == player &&
                    object->getTemplate()->getName().startsWith(prefix.c_str())) {
                    ++count;
                }
            }
            if (count > 0) {
                fprintf(stderr, "LAN_TEST count prefix=%s player=%d count=%d\n", prefix.c_str(), i, count);
            }
        }
    }
    fflush(stderr);
}
