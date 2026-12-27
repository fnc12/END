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

// GameStartSlotRules with the real LobbySlotRules of a map's slot rules and the slots and factions it is given
// (LobbySlotsMock, PlayerTemplateIndexesMock): one test case per function, a section per branch: the calls it makes
// (exactly these, no others) and what it answers. How the start of a game checks the slots, picks a random faction,
// gives starting objects and places the camera by a map's slot rules, and that a map without rules starts as always.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "GameNetwork/GameStartSlotRules.h"
#include "GameNetwork/LobbySlotRules.h"
#include "end_map/slot_rule_values.h"

#include "LobbySlotsMock.h"
#include "PlayerTemplateIndexesMock.h"

#include <optional>
#include <string>
#include <vector>

namespace {
    using end_map::MapSlotRow;
    using end_map::SlotRuleValues;

    using Call = LobbySlotsMock::Call;
    using GetStateCall = LobbySlotsMock::GetStateCall;
    using GetPlayerTemplateCall = LobbySlotsMock::GetPlayerTemplateCall;
    using GetTeamNumberCall = LobbySlotsMock::GetTeamNumberCall;
    using GetStartPositionCall = LobbySlotsMock::GetStartPositionCall;
    using HasDedicatedHostCall = LobbySlotsMock::HasDedicatedHostCall;
    using IndexCall = PlayerTemplateIndexesMock::Call;
    using FindPlayerTemplateIndexCall = PlayerTemplateIndexesMock::FindPlayerTemplateIndexCall;

    constexpr Int americaPlayerTemplate = 3;
    constexpr Int chinaPlayerTemplate = 5;
    constexpr Int glaPlayerTemplate = 7;
    constexpr Int bossPlayerTemplate = 9;

    // The scripted armies map: a human whose faction the map sets (USA), without a start position or starting
    // objects, in team 1 or 2; then two computers the map drives, of USA, China or GLA, at start position 1 or 2, the
    // first in team 1, the second in team 2, with their faction's starting objects.
    std::vector<MapSlotRow> scriptedArmiesSlots() {
        MapSlotRow humanSlotRow;
        humanSlotRow.position = 0;
        humanSlotRow.controller = std::string(SlotRuleValues::humanController);
        humanSlotRow.controllerLocked = true;
        humanSlotRow.factions = "FactionAmerica";
        humanSlotRow.factionHidden = true;
        humanSlotRow.startPositions = std::string(SlotRuleValues::noStartPosition);
        humanSlotRow.teams = "1;2";
        humanSlotRow.startingObjects = std::string(SlotRuleValues::noStartingObjects);
        std::vector<MapSlotRow> mapSlots{humanSlotRow};
        for (std::int64_t position = 1; position <= 2; ++position) {
            MapSlotRow computerSlotRow;
            computerSlotRow.position = position;
            computerSlotRow.controller = std::string(SlotRuleValues::mapController);
            computerSlotRow.controllerLocked = true;
            computerSlotRow.factions = "FactionAmerica;FactionChina;FactionGLA";
            computerSlotRow.difficulty = std::string(SlotRuleValues::mediumDifficulty);
            computerSlotRow.startPositions = "1;2";
            computerSlotRow.teams = std::to_string(position);
            computerSlotRow.startingObjects = std::string(SlotRuleValues::factionStartingObjects);
            mapSlots.push_back(computerSlotRow);
        }
        return mapSlots;
    }

    PlayerTemplateIndexesMock makePlayerTemplateIndexesMock() {
        PlayerTemplateIndexesMock playerTemplateIndexesMock;
        playerTemplateIndexesMock.playerTemplateIndexes = {{"FactionAmerica", americaPlayerTemplate},
                                                           {"FactionChina", chinaPlayerTemplate},
                                                           {"FactionGLA", glaPlayerTemplate}};
        return playerTemplateIndexesMock;
    }

    // The scripted armies game as it starts: the human in slot 0 (USA, team 1), the map's computers in slots 1 and 2
    // (China at start position 1 in team 1, GLA at 2 in team 2), the rest closed.
    LobbySlotsMock scriptedArmiesLobbySlotsMock() {
        LobbySlotsMock lobbySlotsMock;
        lobbySlotsMock.states.at(0) = SLOT_PLAYER;
        lobbySlotsMock.playerTemplates.at(0) = americaPlayerTemplate;
        lobbySlotsMock.teamNumbers.at(0) = 0;
        lobbySlotsMock.states.at(1) = SLOT_MED_AI;
        lobbySlotsMock.playerTemplates.at(1) = chinaPlayerTemplate;
        lobbySlotsMock.teamNumbers.at(1) = 0;
        lobbySlotsMock.startPositions.at(1) = 0;
        lobbySlotsMock.states.at(2) = SLOT_MED_AI;
        lobbySlotsMock.playerTemplates.at(2) = glaPlayerTemplate;
        lobbySlotsMock.teamNumbers.at(2) = 1;
        lobbySlotsMock.startPositions.at(2) = 1;
        return lobbySlotsMock;
    }

    void append(std::vector<Call>& calls, const std::vector<Call>& more) {
        calls.insert(calls.end(), more.begin(), more.end());
    }

    // What LobbySlotRules::findSetupProblem reads of the scripted armies game within its rules.
    std::vector<Call> setupCheckCalls() {
        std::vector<Call> calls{HasDedicatedHostCall{}};
        for (Int slotIndex = 0; slotIndex <= 2; ++slotIndex) {
            append(calls,
                   {GetStateCall{slotIndex},
                    GetPlayerTemplateCall{slotIndex},
                    GetTeamNumberCall{slotIndex},
                    GetStartPositionCall{slotIndex}});
        }
        for (Int slotIndex = 3; slotIndex < MAX_SLOTS; ++slotIndex) {
            calls.push_back(GetStateCall{slotIndex});
        }
        return calls;
    }

    // What findStartProblem reads after the setup check: each slot's state, and the faction of the played ones.
    std::vector<Call> randomFactionCheckCalls() {
        std::vector<Call> calls;
        for (Int slotIndex = 0; slotIndex < MAX_SLOTS; ++slotIndex) {
            calls.push_back(GetStateCall{slotIndex});
            if (slotIndex <= 2) {
                calls.push_back(GetPlayerTemplateCall{slotIndex});
            }
        }
        return calls;
    }

    FindPlayerTemplateIndexCall find(std::string_view playerTemplateName) {
        return FindPlayerTemplateIndexCall{std::string(playerTemplateName)};
    }
}

TEST_CASE("GameStartSlotRules", "[GameStartSlotRules]") {
    const std::vector<MapSlotRow> mapSlots = scriptedArmiesSlots();
    const PlayerTemplateIndexesMock playerTemplateIndexesMock = makePlayerTemplateIndexesMock();
    const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);

    const GameStartSlotRules gameStartSlotRules(lobbySlotRules);

    REQUIRE(playerTemplateIndexesMock.calls.empty());
}

TEST_CASE("GameStartSlotRules", "[findStartProblem]") {
    const std::vector<MapSlotRow> mapSlots = scriptedArmiesSlots();
    PlayerTemplateIndexesMock playerTemplateIndexesMock = makePlayerTemplateIndexesMock();
    LobbySlotsMock lobbySlotsMock = scriptedArmiesLobbySlotsMock();
    const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);
    const GameStartSlotRules gameStartSlotRules(lobbySlotRules);
    const std::vector<Int> randomPlayerTemplates{americaPlayerTemplate, bossPlayerTemplate};

    SECTION("a map without rules: no problem, no call") {
        const std::vector<MapSlotRow> noMapSlots;
        const LobbySlotRules noRules(noMapSlots, playerTemplateIndexesMock);
        const GameStartSlotRules noRulesGameStart(noRules);

        REQUIRE_FALSE(noRulesGameStart.findStartProblem(lobbySlotsMock, randomPlayerTemplates).has_value());
        REQUIRE(lobbySlotsMock.calls.empty());
        REQUIRE(playerTemplateIndexesMock.calls.empty());
    }

    SECTION("slots within the rules, no random faction: no problem") {
        REQUIRE_FALSE(gameStartSlotRules.findStartProblem(lobbySlotsMock, randomPlayerTemplates).has_value());

        std::vector<Call> expectedCalls = setupCheckCalls();
        append(expectedCalls, randomFactionCheckCalls());
        REQUIRE(lobbySlotsMock.calls == expectedCalls);
        const std::vector<IndexCall> expectedIndexCalls{find("FactionAmerica"),
                                                        find("FactionAmerica"),
                                                        find("FactionChina"),
                                                        find("FactionAmerica"),
                                                        find("FactionChina"),
                                                        find("FactionGLA")};
        REQUIRE(playerTemplateIndexesMock.calls == expectedIndexCalls);
    }

    SECTION("a slot that breaks a rule: the lobby's words for it") {
        lobbySlotsMock.teamNumbers.at(0) = 2;

        REQUIRE(gameStartSlotRules.findStartProblem(lobbySlotsMock, randomPlayerTemplates) ==
                std::optional<std::string>("The map's slot 1 does not offer team 3."));

        const std::vector<Call> expectedCalls{HasDedicatedHostCall{},
                                              GetStateCall{0},
                                              GetPlayerTemplateCall{0},
                                              GetTeamNumberCall{0}};
        REQUIRE(lobbySlotsMock.calls == expectedCalls);
        const std::vector<IndexCall> expectedIndexCalls{find("FactionAmerica")};
        REQUIRE(playerTemplateIndexesMock.calls == expectedIndexCalls);
    }

    SECTION("a random faction with one of the game's factions the slot offers: no problem") {
        lobbySlotsMock.playerTemplates.at(1) = PLAYERTEMPLATE_RANDOM;

        REQUIRE_FALSE(gameStartSlotRules.findStartProblem(lobbySlotsMock, randomPlayerTemplates).has_value());

        std::vector<Call> expectedCalls = setupCheckCalls();
        append(expectedCalls, randomFactionCheckCalls());
        REQUIRE(lobbySlotsMock.calls == expectedCalls);
        // The setup check: slot 0's and slot 2's factions (slot 1's random needs none); then slot 1's random pick
        // offers USA and not the boss.
        const std::vector<IndexCall> expectedIndexCalls{find("FactionAmerica"),
                                                        find("FactionAmerica"),
                                                        find("FactionChina"),
                                                        find("FactionGLA"),
                                                        find("FactionAmerica"),
                                                        find("FactionAmerica"),
                                                        find("FactionChina"),
                                                        find("FactionGLA")};
        REQUIRE(playerTemplateIndexesMock.calls == expectedIndexCalls);
    }

    SECTION("a random faction with none of the game's factions the slot offers: refused") {
        lobbySlotsMock.playerTemplates.at(1) = PLAYERTEMPLATE_RANDOM;
        const std::vector<Int> bossOnly{bossPlayerTemplate};

        REQUIRE(gameStartSlotRules.findStartProblem(lobbySlotsMock, bossOnly) ==
                std::optional<std::string>("The map's slot 2 offers no faction of this game to pick at random."));

        std::vector<Call> expectedCalls = setupCheckCalls();
        append(expectedCalls, {GetStateCall{0}, GetPlayerTemplateCall{0}, GetStateCall{1}, GetPlayerTemplateCall{1}});
        REQUIRE(lobbySlotsMock.calls == expectedCalls);
        const std::vector<IndexCall> expectedIndexCalls{find("FactionAmerica"),
                                                        find("FactionAmerica"),
                                                        find("FactionChina"),
                                                        find("FactionGLA"),
                                                        find("FactionAmerica"),
                                                        find("FactionChina"),
                                                        find("FactionGLA")};
        REQUIRE(playerTemplateIndexesMock.calls == expectedIndexCalls);
    }
}

TEST_CASE("GameStartSlotRules", "[findRandomPlayerTemplates]") {
    const std::vector<MapSlotRow> mapSlots = scriptedArmiesSlots();
    PlayerTemplateIndexesMock playerTemplateIndexesMock = makePlayerTemplateIndexesMock();
    const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);
    const GameStartSlotRules gameStartSlotRules(lobbySlotRules);
    const std::vector<Int> randomPlayerTemplates{americaPlayerTemplate,
                                                 chinaPlayerTemplate,
                                                 glaPlayerTemplate,
                                                 bossPlayerTemplate};

    SECTION("a map without rules: all of them, in their order") {
        const std::vector<MapSlotRow> noMapSlots;
        const LobbySlotRules noRules(noMapSlots, playerTemplateIndexesMock);
        const GameStartSlotRules noRulesGameStart(noRules);

        REQUIRE(noRulesGameStart.findRandomPlayerTemplates(1, randomPlayerTemplates) == randomPlayerTemplates);
        REQUIRE(playerTemplateIndexesMock.calls.empty());
    }

    SECTION("a slot with a list: the ones it offers, in their order") {
        const std::vector<Int> expectedPlayerTemplates{americaPlayerTemplate, chinaPlayerTemplate, glaPlayerTemplate};

        REQUIRE(gameStartSlotRules.findRandomPlayerTemplates(1, randomPlayerTemplates) == expectedPlayerTemplates);

        const std::vector<IndexCall> expectedIndexCalls{find("FactionAmerica"),
                                                        find("FactionAmerica"),
                                                        find("FactionChina"),
                                                        find("FactionAmerica"),
                                                        find("FactionChina"),
                                                        find("FactionGLA"),
                                                        find("FactionAmerica"),
                                                        find("FactionChina"),
                                                        find("FactionGLA")};
        REQUIRE(playerTemplateIndexesMock.calls == expectedIndexCalls);
    }

    SECTION("none of them offered: none") {
        const std::vector<Int> bossOnly{bossPlayerTemplate};

        REQUIRE(gameStartSlotRules.findRandomPlayerTemplates(0, bossOnly).empty());

        const std::vector<IndexCall> expectedIndexCalls{find("FactionAmerica")};
        REQUIRE(playerTemplateIndexesMock.calls == expectedIndexCalls);
    }
}

TEST_CASE("GameStartSlotRules", "[placesStartingObjects]") {
    const std::vector<MapSlotRow> mapSlots = scriptedArmiesSlots();
    const PlayerTemplateIndexesMock playerTemplateIndexesMock = makePlayerTemplateIndexesMock();
    const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);
    const GameStartSlotRules gameStartSlotRules(lobbySlotRules);

    SECTION("by the map's rules: a start position and the faction's starting objects") {
        const auto [slotIndex, startPosition, expectedPlaces] = GENERATE(table<Int, Int, Bool>({
            {1, 0, TRUE},
            {2, 1, TRUE},
            {1, -1, FALSE},
            {0, -1, FALSE},
            {0, 0, FALSE},
        }));

        REQUIRE(gameStartSlotRules.placesStartingObjects(slotIndex, startPosition) == expectedPlaces);
    }

    SECTION("a map without rules: every slot with a start position, as always") {
        const std::vector<MapSlotRow> noMapSlots;
        const LobbySlotRules noRules(noMapSlots, playerTemplateIndexesMock);
        const GameStartSlotRules noRulesGameStart(noRules);

        REQUIRE(noRulesGameStart.placesStartingObjects(0, 0));
        REQUIRE_FALSE(noRulesGameStart.placesStartingObjects(0, -1));
    }
    REQUIRE(playerTemplateIndexesMock.calls.empty());
}

TEST_CASE("GameStartSlotRules", "[drivesWithSkirmishAI]") {
    const PlayerTemplateIndexesMock playerTemplateIndexesMock = makePlayerTemplateIndexesMock();

    SECTION("by the map's rules: the map's computers get none, a computer slot and any slot get it") {
        std::vector<MapSlotRow> mapSlots = scriptedArmiesSlots();
        MapSlotRow computerSlotRow = mapSlots.at(2);
        computerSlotRow.position = 3;
        computerSlotRow.controller = std::string(SlotRuleValues::computerController);
        mapSlots.push_back(computerSlotRow);
        MapSlotRow anySlotRow = mapSlots.at(2);
        anySlotRow.position = 4;
        anySlotRow.controller = std::string(SlotRuleValues::anyController);
        mapSlots.push_back(anySlotRow);
        const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);
        const GameStartSlotRules gameStartSlotRules(lobbySlotRules);
        const auto [slotIndex, expectedDrives] = GENERATE(table<Int, bool>({
            {0, true},
            {1, false},
            {2, false},
            {3, true},
            {4, true},
            {5, true},
        }));

        REQUIRE(gameStartSlotRules.drivesWithSkirmishAI(slotIndex) == expectedDrives);
    }

    SECTION("a map without rules: every slot, as always") {
        const std::vector<MapSlotRow> noMapSlots;
        const LobbySlotRules noRules(noMapSlots, playerTemplateIndexesMock);
        const GameStartSlotRules noRulesGameStart(noRules);
        const Int slotIndex = GENERATE(0, 1, MAX_SLOTS - 1);

        REQUIRE(noRulesGameStart.drivesWithSkirmishAI(slotIndex));
    }
    REQUIRE(playerTemplateIndexesMock.calls.empty());
}

TEST_CASE("GameStartSlotRules", "[findCameraStartPosition]") {
    const std::vector<MapSlotRow> mapSlots = scriptedArmiesSlots();
    const PlayerTemplateIndexesMock playerTemplateIndexesMock = makePlayerTemplateIndexesMock();
    LobbySlotsMock lobbySlotsMock = scriptedArmiesLobbySlotsMock();
    const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);
    const GameStartSlotRules gameStartSlotRules(lobbySlotRules);

    SECTION("a map without rules: the local player's own start position") {
        const std::vector<MapSlotRow> noMapSlots;
        const LobbySlotRules noRules(noMapSlots, playerTemplateIndexesMock);
        const GameStartSlotRules noRulesGameStart(noRules);
        lobbySlotsMock.startPositions.at(0) = 3;

        REQUIRE(noRulesGameStart.findCameraStartPosition(0, lobbySlotsMock) == 3);

        const std::vector<Call> expectedCalls{GetStartPositionCall{0}};
        REQUIRE(lobbySlotsMock.calls == expectedCalls);
    }

    SECTION("a slot that takes a start position: its own") {
        REQUIRE(gameStartSlotRules.findCameraStartPosition(2, lobbySlotsMock) == 1);

        const std::vector<Call> expectedCalls{GetStartPositionCall{2}};
        REQUIRE(lobbySlotsMock.calls == expectedCalls);
    }

    SECTION("a slot without one in team 1: the first ally's, slot 2 at start position 1") {
        REQUIRE(gameStartSlotRules.findCameraStartPosition(0, lobbySlotsMock) == 0);

        const std::vector<Call> expectedCalls{GetTeamNumberCall{0},
                                              GetStateCall{1},
                                              GetTeamNumberCall{1},
                                              GetStartPositionCall{1}};
        REQUIRE(lobbySlotsMock.calls == expectedCalls);
    }

    SECTION("a slot without one in team 2: past the other team to its ally, slot 3 at start position 2") {
        lobbySlotsMock.teamNumbers.at(0) = 1;

        REQUIRE(gameStartSlotRules.findCameraStartPosition(0, lobbySlotsMock) == 1);

        const std::vector<Call> expectedCalls{GetTeamNumberCall{0},
                                              GetStateCall{1},
                                              GetTeamNumberCall{1},
                                              GetStateCall{2},
                                              GetTeamNumberCall{2},
                                              GetStartPositionCall{2}};
        REQUIRE(lobbySlotsMock.calls == expectedCalls);
    }

    SECTION("an ally without a start position is passed over") {
        lobbySlotsMock.startPositions.at(1) = -1;

        REQUIRE(gameStartSlotRules.findCameraStartPosition(0, lobbySlotsMock) == -1);

        std::vector<Call> expectedCalls{GetTeamNumberCall{0},
                                        GetStateCall{1},
                                        GetTeamNumberCall{1},
                                        GetStartPositionCall{1},
                                        GetStateCall{2},
                                        GetTeamNumberCall{2}};
        for (Int slotIndex = 3; slotIndex < MAX_SLOTS; ++slotIndex) {
            expectedCalls.push_back(GetStateCall{slotIndex});
        }
        REQUIRE(lobbySlotsMock.calls == expectedCalls);
    }

    SECTION("a slot without one and without a team: none") {
        lobbySlotsMock.teamNumbers.at(0) = -1;

        REQUIRE(gameStartSlotRules.findCameraStartPosition(0, lobbySlotsMock) == -1);

        const std::vector<Call> expectedCalls{GetTeamNumberCall{0}};
        REQUIRE(lobbySlotsMock.calls == expectedCalls);
    }
    REQUIRE(playerTemplateIndexesMock.calls.empty());
}
