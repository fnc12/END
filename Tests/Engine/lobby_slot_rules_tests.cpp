// LobbySlotRules with the slots and factions it is given (LobbySlotsMock, PlayerTemplateIndexesMock): one test case
// per LobbySlotRules function, a section per branch: the calls it makes (exactly these, no others) and what it
// answers. How the skirmish and LAN lobbies set up, keep and check their slots by a map's slot rules, and that a map
// without rules changes nothing.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "GameNetwork/LobbySlotRules.h"
#include "end_map/slot_rule_values.h"

#include "LobbySlotsMock.h"
#include "PlayerTemplateIndexesMock.h"

#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace {
    using end_map::MapSlotRow;
    using end_map::SlotRuleValues;

    using Call = LobbySlotsMock::Call;
    using GetStateCall = LobbySlotsMock::GetStateCall;
    using SetStateCall = LobbySlotsMock::SetStateCall;
    using GetPlayerTemplateCall = LobbySlotsMock::GetPlayerTemplateCall;
    using SetPlayerTemplateCall = LobbySlotsMock::SetPlayerTemplateCall;
    using GetTeamNumberCall = LobbySlotsMock::GetTeamNumberCall;
    using SetTeamNumberCall = LobbySlotsMock::SetTeamNumberCall;
    using GetStartPositionCall = LobbySlotsMock::GetStartPositionCall;
    using SetStartPositionCall = LobbySlotsMock::SetStartPositionCall;
    using HasDedicatedHostCall = LobbySlotsMock::HasDedicatedHostCall;
    using IndexCall = PlayerTemplateIndexesMock::Call;
    using FindPlayerTemplateIndexCall = PlayerTemplateIndexesMock::FindPlayerTemplateIndexCall;

    constexpr Int americaPlayerTemplate = 3;
    constexpr Int chinaPlayerTemplate = 5;
    constexpr Int glaPlayerTemplate = 7;
    constexpr Int bossPlayerTemplate = 9;

    MapSlotRow slotRow(std::int64_t position, std::string_view controller) {
        MapSlotRow mapSlotRow;
        mapSlotRow.position = position;
        mapSlotRow.controller = std::string(controller);
        mapSlotRow.startingObjects = std::string(SlotRuleValues::factionStartingObjects);
        return mapSlotRow;
    }

    // A human whose faction the map sets, without a start position, in team 1 or 2; then two computers the map
    // drives, medium by default, of USA, China or GLA, at start position 1 or 2, one in team 1, one in team 2.
    std::vector<MapSlotRow> scriptedArmiesSlots() {
        MapSlotRow humanSlotRow = slotRow(0, SlotRuleValues::humanController);
        humanSlotRow.controllerLocked = true;
        humanSlotRow.factions = "FactionAmerica";
        humanSlotRow.factionHidden = true;
        humanSlotRow.startPositions = std::string(SlotRuleValues::noStartPosition);
        humanSlotRow.teams = "1;2";
        humanSlotRow.startingObjects = std::string(SlotRuleValues::noStartingObjects);
        std::vector<MapSlotRow> mapSlots{humanSlotRow};
        for (std::int64_t position = 1; position <= 2; ++position) {
            MapSlotRow computerSlotRow = slotRow(position, SlotRuleValues::mapController);
            computerSlotRow.controllerLocked = true;
            computerSlotRow.factions = "FactionAmerica;FactionChina;FactionGLA";
            computerSlotRow.difficulty = std::string(SlotRuleValues::mediumDifficulty);
            computerSlotRow.startPositions = "1;2";
            computerSlotRow.teams = std::to_string(position);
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

    // The lobby of the scripted armies map as the rules want it: the human in slot 0 (USA, team 1), the map's
    // computers in slots 1 and 2 (China at start position 1 in team 1, GLA at 2 in team 2), the rest closed.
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

    // The GetStateCall of each slot from firstSlotIndex to the last, appended to calls.
    void appendGetStateCalls(std::vector<Call>& calls, Int firstSlotIndex) {
        for (Int slotIndex = firstSlotIndex; slotIndex < MAX_SLOTS; ++slotIndex) {
            calls.push_back(GetStateCall{slotIndex});
        }
    }
}

TEST_CASE("LobbySlotRules", "[LobbySlotRules]") {
    const std::vector<MapSlotRow> mapSlots = scriptedArmiesSlots();
    const PlayerTemplateIndexesMock playerTemplateIndexesMock = makePlayerTemplateIndexesMock();

    const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);

    REQUIRE(playerTemplateIndexesMock.calls.empty());
}

TEST_CASE("LobbySlotRules", "[hasRules]") {
    const PlayerTemplateIndexesMock playerTemplateIndexesMock = makePlayerTemplateIndexesMock();

    SECTION("a map with slot rows has rules") {
        const std::vector<MapSlotRow> mapSlots = scriptedArmiesSlots();
        const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);

        REQUIRE(lobbySlotRules.hasRules());
    }

    SECTION("a map without slot rows has none") {
        const std::vector<MapSlotRow> mapSlots;
        const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);

        REQUIRE_FALSE(lobbySlotRules.hasRules());
    }
    REQUIRE(playerTemplateIndexesMock.calls.empty());
}

TEST_CASE("LobbySlotRules", "[findHostingProblem]") {
    const PlayerTemplateIndexesMock playerTemplateIndexesMock = makePlayerTemplateIndexesMock();
    std::vector<MapSlotRow> mapSlots = scriptedArmiesSlots();

    SECTION("a map without rules: no problem, with a dedicated host too") {
        mapSlots.clear();
        const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);
        const Bool dedicatedHost = GENERATE(FALSE, TRUE);

        REQUIRE_FALSE(lobbySlotRules.findHostingProblem(dedicatedHost).has_value());
    }

    SECTION("slot 0 a human or anyone may take: no problem") {
        mapSlots.at(0).controller =
            GENERATE(std::string(SlotRuleValues::humanController), std::string(SlotRuleValues::anyController));
        const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);

        REQUIRE_FALSE(lobbySlotRules.findHostingProblem(FALSE).has_value());
    }

    SECTION("slot 0 for a computer: the host cannot sit there") {
        mapSlots.at(0).controller =
            GENERATE(std::string(SlotRuleValues::computerController), std::string(SlotRuleValues::mapController));
        const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);

        const std::optional<std::string> problem = lobbySlotRules.findHostingProblem(FALSE);

        REQUIRE(problem == "The map's slot 1 is not one a human may take, and the lobby seats the host there.");
    }

    SECTION("a dedicated host watches from slot 0: refused") {
        const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);

        const std::optional<std::string> problem = lobbySlotRules.findHostingProblem(TRUE);

        REQUIRE(problem == "A dedicated host cannot host a map with slot rules.");
    }
    REQUIRE(playerTemplateIndexesMock.calls.empty());
}

TEST_CASE("LobbySlotRules", "[setUpSlots]") {
    PlayerTemplateIndexesMock playerTemplateIndexesMock = makePlayerTemplateIndexesMock();
    LobbySlotsMock lobbySlotsMock;

    SECTION("a map without rules: no call, nothing changes") {
        const std::vector<MapSlotRow> mapSlots;
        const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);
        lobbySlotsMock.states.at(1) = SLOT_EASY_AI;

        lobbySlotRules.setUpSlots(lobbySlotsMock);

        REQUIRE(lobbySlotsMock.calls.empty());
        REQUIRE(playerTemplateIndexesMock.calls.empty());
    }

    SECTION("computer slots take their computer, the slots after the map's close, a seated human stays") {
        const std::vector<MapSlotRow> mapSlots = scriptedArmiesSlots();
        const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);
        lobbySlotsMock.states.at(0) = SLOT_PLAYER;
        lobbySlotsMock.states.at(1) = SLOT_CLOSED;
        lobbySlotsMock.states.at(2) = SLOT_OPEN;
        lobbySlotsMock.states.at(3) = SLOT_EASY_AI;
        lobbySlotsMock.states.at(4) = SLOT_OPEN;

        lobbySlotRules.setUpSlots(lobbySlotsMock);

        std::vector<Call> expectedCalls{GetStateCall{0},
                                        GetStateCall{1},
                                        SetStateCall{1, SLOT_MED_AI},
                                        GetStateCall{2},
                                        SetStateCall{2, SLOT_MED_AI},
                                        GetStateCall{3},
                                        SetStateCall{3, SLOT_CLOSED},
                                        GetStateCall{4},
                                        SetStateCall{4, SLOT_CLOSED},
                                        GetStateCall{5},
                                        GetStateCall{6},
                                        GetStateCall{7},
                                        // keepSlotsWithinRules: the human's hidden faction and first team.
                                        GetStateCall{0},
                                        GetStateCall{0},
                                        GetPlayerTemplateCall{0},
                                        SetPlayerTemplateCall{0, americaPlayerTemplate},
                                        GetTeamNumberCall{0},
                                        SetTeamNumberCall{0, 0},
                                        GetStartPositionCall{0},
                                        // The computers: a random faction of theirs, their team.
                                        GetStateCall{1},
                                        GetStateCall{1},
                                        GetPlayerTemplateCall{1},
                                        GetTeamNumberCall{1},
                                        SetTeamNumberCall{1, 0},
                                        GetStartPositionCall{1},
                                        GetStateCall{2},
                                        GetStateCall{2},
                                        GetPlayerTemplateCall{2},
                                        GetTeamNumberCall{2},
                                        SetTeamNumberCall{2, 1},
                                        GetStartPositionCall{2}};
        appendGetStateCalls(expectedCalls, 3);
        REQUIRE(lobbySlotsMock.calls == expectedCalls);
        const std::vector<IndexCall> expectedIndexCalls{FindPlayerTemplateIndexCall{"FactionAmerica"}};
        REQUIRE(playerTemplateIndexesMock.calls == expectedIndexCalls);
    }

    SECTION("a computer slot of another difficulty takes the map's") {
        std::vector<MapSlotRow> mapSlots{slotRow(0, SlotRuleValues::humanController),
                                         slotRow(1, SlotRuleValues::mapController)};
        mapSlots.at(1).difficulty = std::string(SlotRuleValues::mediumDifficulty);
        const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);
        lobbySlotsMock.states.at(0) = SLOT_PLAYER;
        lobbySlotsMock.states.at(1) = SLOT_EASY_AI;

        lobbySlotRules.setUpSlots(lobbySlotsMock);

        REQUIRE(lobbySlotsMock.states.at(1) == SLOT_MED_AI);
        std::vector<Call> expectedCalls{GetStateCall{0}, GetStateCall{1}, SetStateCall{1, SLOT_MED_AI}};
        appendGetStateCalls(expectedCalls, 2);
        // keepSlotsWithinRules: no list, nothing to change.
        expectedCalls.insert(expectedCalls.end(),
                             {GetStateCall{0},
                              GetStateCall{0},
                              GetPlayerTemplateCall{0},
                              GetTeamNumberCall{0},
                              GetStartPositionCall{0},
                              GetStateCall{1},
                              GetStateCall{1},
                              GetPlayerTemplateCall{1},
                              GetTeamNumberCall{1},
                              GetStartPositionCall{1}});
        appendGetStateCalls(expectedCalls, 2);
        REQUIRE(lobbySlotsMock.calls == expectedCalls);
        REQUIRE(playerTemplateIndexesMock.calls.empty());
    }

    SECTION("a computer slot without the map's difficulty keeps its own, a human slot is opened, anyone's is kept") {
        std::vector<MapSlotRow> mapSlots{slotRow(0, SlotRuleValues::anyController),
                                         slotRow(1, SlotRuleValues::computerController),
                                         slotRow(2, SlotRuleValues::humanController),
                                         slotRow(3, SlotRuleValues::anyController)};
        const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);
        lobbySlotsMock.states.at(0) = SLOT_PLAYER;
        lobbySlotsMock.states.at(1) = SLOT_BRUTAL_AI;
        lobbySlotsMock.states.at(2) = SLOT_EASY_AI;
        lobbySlotsMock.states.at(3) = SLOT_CLOSED;

        lobbySlotRules.setUpSlots(lobbySlotsMock);

        std::vector<Call> expectedCalls{GetStateCall{0},
                                        GetStateCall{1},
                                        GetStateCall{2},
                                        SetStateCall{2, SLOT_OPEN},
                                        GetStateCall{3}};
        appendGetStateCalls(expectedCalls, 4);
        // keepSlotsWithinRules: no list, nothing to change.
        expectedCalls.insert(expectedCalls.end(),
                             {GetStateCall{0},
                              GetStateCall{0},
                              GetPlayerTemplateCall{0},
                              GetTeamNumberCall{0},
                              GetStartPositionCall{0},
                              GetStateCall{1},
                              GetStateCall{1},
                              GetPlayerTemplateCall{1},
                              GetTeamNumberCall{1},
                              GetStartPositionCall{1},
                              GetStateCall{2},
                              GetStateCall{2},
                              GetStateCall{3},
                              GetStateCall{3}});
        appendGetStateCalls(expectedCalls, 4);
        REQUIRE(lobbySlotsMock.calls == expectedCalls);
        REQUIRE(playerTemplateIndexesMock.calls.empty());
    }
}

TEST_CASE("LobbySlotRules", "[keepSlotsWithinRules]") {
    PlayerTemplateIndexesMock playerTemplateIndexesMock = makePlayerTemplateIndexesMock();
    LobbySlotsMock lobbySlotsMock = scriptedArmiesLobbySlotsMock();

    SECTION("a map without rules: no call") {
        const std::vector<MapSlotRow> mapSlots;
        const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);

        lobbySlotRules.keepSlotsWithinRules(lobbySlotsMock);

        REQUIRE(lobbySlotsMock.calls.empty());
        REQUIRE(playerTemplateIndexesMock.calls.empty());
    }

    std::vector<MapSlotRow> mapSlots = scriptedArmiesSlots();
    const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);

    SECTION("slots within their rules: read, nothing changed") {
        lobbySlotRules.keepSlotsWithinRules(lobbySlotsMock);

        std::vector<Call> expectedCalls{GetStateCall{0},
                                        GetStateCall{0},
                                        GetPlayerTemplateCall{0},
                                        GetTeamNumberCall{0},
                                        GetStartPositionCall{0},
                                        GetStateCall{1},
                                        GetStateCall{1},
                                        GetPlayerTemplateCall{1},
                                        GetTeamNumberCall{1},
                                        GetStartPositionCall{1},
                                        GetStateCall{2},
                                        GetStateCall{2},
                                        GetPlayerTemplateCall{2},
                                        GetTeamNumberCall{2},
                                        GetStartPositionCall{2}};
        appendGetStateCalls(expectedCalls, 3);
        REQUIRE(lobbySlotsMock.calls == expectedCalls);
        const std::vector<IndexCall> expectedIndexCalls{FindPlayerTemplateIndexCall{"FactionAmerica"},
                                                        FindPlayerTemplateIndexCall{"FactionAmerica"},
                                                        FindPlayerTemplateIndexCall{"FactionChina"},
                                                        FindPlayerTemplateIndexCall{"FactionAmerica"},
                                                        FindPlayerTemplateIndexCall{"FactionChina"},
                                                        FindPlayerTemplateIndexCall{"FactionGLA"}};
        REQUIRE(playerTemplateIndexesMock.calls == expectedIndexCalls);
    }

    SECTION("what breaks a rule is set back: state, faction, team, start position; a human in a computer slot stays") {
        // A computer of the map's slot closed, a faction it does not offer, a team and a start position it does not.
        lobbySlotsMock.states.at(1) = SLOT_CLOSED;
        lobbySlotsMock.states.at(2) = SLOT_PLAYER;
        lobbySlotsMock.playerTemplates.at(2) = bossPlayerTemplate;
        lobbySlotsMock.teamNumbers.at(2) = 3;
        lobbySlotsMock.startPositions.at(2) = 4;
        // An open slot after the map's.
        lobbySlotsMock.states.at(3) = SLOT_OPEN;

        lobbySlotRules.keepSlotsWithinRules(lobbySlotsMock);

        std::vector<Call> expectedCalls{GetStateCall{0},
                                        GetStateCall{0},
                                        GetPlayerTemplateCall{0},
                                        GetTeamNumberCall{0},
                                        GetStartPositionCall{0},
                                        GetStateCall{1},
                                        SetStateCall{1, SLOT_MED_AI},
                                        GetStateCall{1},
                                        GetPlayerTemplateCall{1},
                                        GetTeamNumberCall{1},
                                        GetStartPositionCall{1},
                                        GetStateCall{2},
                                        GetStateCall{2},
                                        GetPlayerTemplateCall{2},
                                        SetPlayerTemplateCall{2, PLAYERTEMPLATE_RANDOM},
                                        GetTeamNumberCall{2},
                                        SetTeamNumberCall{2, 1},
                                        GetStartPositionCall{2},
                                        SetStartPositionCall{2, -1},
                                        GetStateCall{3},
                                        SetStateCall{3, SLOT_CLOSED}};
        appendGetStateCalls(expectedCalls, 4);
        REQUIRE(lobbySlotsMock.calls == expectedCalls);
        const std::vector<IndexCall> expectedIndexCalls{FindPlayerTemplateIndexCall{"FactionAmerica"},
                                                        FindPlayerTemplateIndexCall{"FactionAmerica"},
                                                        FindPlayerTemplateIndexCall{"FactionChina"},
                                                        FindPlayerTemplateIndexCall{"FactionAmerica"},
                                                        FindPlayerTemplateIndexCall{"FactionChina"},
                                                        FindPlayerTemplateIndexCall{"FactionGLA"}};
        REQUIRE(playerTemplateIndexesMock.calls == expectedIndexCalls);
    }

    SECTION("a hidden faction no PlayerTemplate has: the slot's faction stays") {
        mapSlots.at(0).factions = "FactionMars";
        lobbySlotsMock.playerTemplates.at(0) = PLAYERTEMPLATE_RANDOM;
        lobbySlotsMock.states.at(1) = SLOT_OPEN;
        lobbySlotsMock.states.at(2) = SLOT_OPEN;

        lobbySlotRules.keepSlotsWithinRules(lobbySlotsMock);

        std::vector<Call> expectedCalls{GetStateCall{0},
                                        GetStateCall{0},
                                        GetPlayerTemplateCall{0},
                                        GetTeamNumberCall{0},
                                        GetStartPositionCall{0},
                                        GetStateCall{1},
                                        SetStateCall{1, SLOT_MED_AI},
                                        GetStateCall{1},
                                        GetPlayerTemplateCall{1},
                                        GetTeamNumberCall{1},
                                        GetStartPositionCall{1},
                                        GetStateCall{2},
                                        SetStateCall{2, SLOT_MED_AI},
                                        GetStateCall{2},
                                        GetPlayerTemplateCall{2},
                                        GetTeamNumberCall{2},
                                        GetStartPositionCall{2}};
        appendGetStateCalls(expectedCalls, 3);
        REQUIRE(lobbySlotsMock.calls == expectedCalls);
        const std::vector<IndexCall> expectedIndexCalls{FindPlayerTemplateIndexCall{"FactionMars"},
                                                        FindPlayerTemplateIndexCall{"FactionAmerica"},
                                                        FindPlayerTemplateIndexCall{"FactionChina"},
                                                        FindPlayerTemplateIndexCall{"FactionAmerica"},
                                                        FindPlayerTemplateIndexCall{"FactionChina"},
                                                        FindPlayerTemplateIndexCall{"FactionGLA"}};
        REQUIRE(playerTemplateIndexesMock.calls == expectedIndexCalls);
        REQUIRE(lobbySlotsMock.playerTemplates.at(0) == PLAYERTEMPLATE_RANDOM);
    }
}

TEST_CASE("LobbySlotRules", "[allowsState]") {
    const PlayerTemplateIndexesMock playerTemplateIndexesMock = makePlayerTemplateIndexesMock();
    std::vector<MapSlotRow> mapSlots{slotRow(0, SlotRuleValues::anyController)};
    const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);
    const auto allowedStates = [](const LobbySlotRules& rules, Int slotIndex) {
        std::vector<SlotState> slotStates;
        for (const SlotState slotState:
             {SLOT_OPEN, SLOT_CLOSED, SLOT_EASY_AI, SLOT_MED_AI, SLOT_BRUTAL_AI, SLOT_PLAYER}) {
            if (rules.allowsState(slotIndex, slotState)) {
                slotStates.push_back(slotState);
            }
        }
        return slotStates;
    };
    const std::vector<SlotState> everyState{SLOT_OPEN,
                                            SLOT_CLOSED,
                                            SLOT_EASY_AI,
                                            SLOT_MED_AI,
                                            SLOT_BRUTAL_AI,
                                            SLOT_PLAYER};

    SECTION("a map without rules: every state, in every slot") {
        const std::vector<MapSlotRow> noMapSlots;
        const LobbySlotRules noRules(noMapSlots, playerTemplateIndexesMock);
        const Int slotIndex = GENERATE(0, 3, 7);

        REQUIRE(allowedStates(noRules, slotIndex) == everyState);
    }

    SECTION("a slot after the map's: closed only") {
        REQUIRE(allowedStates(lobbySlotRules, 1) == std::vector<SlotState>{SLOT_CLOSED});
    }

    SECTION("a slot without a locked controller: every state") {
        mapSlots.at(0).controller = GENERATE(std::string(SlotRuleValues::anyController),
                                             std::string(SlotRuleValues::humanController),
                                             std::string(SlotRuleValues::computerController));

        REQUIRE(allowedStates(lobbySlotRules, 0) == everyState);
    }

    SECTION("a locked human slot: open or a human") {
        mapSlots.at(0).controller = std::string(SlotRuleValues::humanController);
        mapSlots.at(0).controllerLocked = true;

        REQUIRE(allowedStates(lobbySlotRules, 0) == std::vector<SlotState>{SLOT_OPEN, SLOT_PLAYER});
    }

    SECTION("a locked computer slot: a computer of any difficulty") {
        mapSlots.at(0).controller =
            GENERATE(std::string(SlotRuleValues::computerController), std::string(SlotRuleValues::mapController));
        mapSlots.at(0).controllerLocked = true;

        REQUIRE(allowedStates(lobbySlotRules, 0) == std::vector<SlotState>{SLOT_EASY_AI, SLOT_MED_AI, SLOT_BRUTAL_AI});
    }

    SECTION("a locked difficulty: only its computer") {
        mapSlots.at(0).controller = std::string(SlotRuleValues::computerController);
        mapSlots.at(0).controllerLocked = true;
        mapSlots.at(0).difficultyLocked = true;
        const auto [difficulty, slotState] = GENERATE(std::pair(SlotRuleValues::easyDifficulty, SLOT_EASY_AI),
                                                      std::pair(SlotRuleValues::mediumDifficulty, SLOT_MED_AI),
                                                      std::pair(SlotRuleValues::hardDifficulty, SLOT_BRUTAL_AI));
        mapSlots.at(0).difficulty = std::string(difficulty);

        REQUIRE(allowedStates(lobbySlotRules, 0) == std::vector<SlotState>{slotState});
    }

    SECTION("a locked difficulty in a slot whose controller may change: its computer, open, closed, a human") {
        mapSlots.at(0).controller = std::string(SlotRuleValues::computerController);
        mapSlots.at(0).difficultyLocked = true;
        mapSlots.at(0).difficulty = std::string(SlotRuleValues::hardDifficulty);

        REQUIRE(allowedStates(lobbySlotRules, 0) ==
                std::vector<SlotState>{SLOT_OPEN, SLOT_CLOSED, SLOT_BRUTAL_AI, SLOT_PLAYER});
    }
    REQUIRE(playerTemplateIndexesMock.calls.empty());
}

TEST_CASE("LobbySlotRules", "[isControllerLocked]") {
    const PlayerTemplateIndexesMock playerTemplateIndexesMock = makePlayerTemplateIndexesMock();
    std::vector<MapSlotRow> mapSlots = scriptedArmiesSlots();
    const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);

    SECTION("a map without rules: nothing is locked") {
        const std::vector<MapSlotRow> noMapSlots;
        const LobbySlotRules noRules(noMapSlots, playerTemplateIndexesMock);
        const Int slotIndex = GENERATE(0, 4);

        REQUIRE_FALSE(noRules.isControllerLocked(slotIndex));
    }

    SECTION("a slot after the map's: locked closed") {
        REQUIRE(lobbySlotRules.isControllerLocked(3));
    }

    SECTION("a controller that may change: not locked") {
        mapSlots.at(1).controllerLocked = false;

        REQUIRE_FALSE(lobbySlotRules.isControllerLocked(1));
    }

    SECTION("a locked human slot: locked") {
        REQUIRE(lobbySlotRules.isControllerLocked(0));
    }

    SECTION("a locked computer: its difficulty may still change, unless it is locked too") {
        REQUIRE_FALSE(lobbySlotRules.isControllerLocked(1));
        mapSlots.at(1).difficultyLocked = true;

        REQUIRE(lobbySlotRules.isControllerLocked(1));
    }
    REQUIRE(playerTemplateIndexesMock.calls.empty());
}

TEST_CASE("LobbySlotRules", "[isMapControlled]") {
    const PlayerTemplateIndexesMock playerTemplateIndexesMock = makePlayerTemplateIndexesMock();
    std::vector<MapSlotRow> mapSlots = scriptedArmiesSlots();
    const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);

    SECTION("a slot of the map's computer") {
        REQUIRE(lobbySlotRules.isMapControlled(1));
    }

    SECTION("a slot of a human, of a skirmish computer, after the map's slots, of a map without rules") {
        mapSlots.at(1).controller = std::string(SlotRuleValues::computerController);
        REQUIRE_FALSE(lobbySlotRules.isMapControlled(0));
        REQUIRE_FALSE(lobbySlotRules.isMapControlled(1));
        REQUIRE_FALSE(lobbySlotRules.isMapControlled(5));
        const std::vector<MapSlotRow> noMapSlots;
        const LobbySlotRules noRules(noMapSlots, playerTemplateIndexesMock);
        REQUIRE_FALSE(noRules.isMapControlled(2));
    }
    REQUIRE(playerTemplateIndexesMock.calls.empty());
}

TEST_CASE("LobbySlotRules", "[isFactionHidden]") {
    const PlayerTemplateIndexesMock playerTemplateIndexesMock = makePlayerTemplateIndexesMock();
    std::vector<MapSlotRow> mapSlots = scriptedArmiesSlots();
    const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);

    SECTION("a slot whose faction the map sets") {
        REQUIRE(lobbySlotRules.isFactionHidden(0));
    }

    SECTION("a slot with a faction to choose, after the map's slots, of a map without rules") {
        REQUIRE_FALSE(lobbySlotRules.isFactionHidden(1));
        REQUIRE_FALSE(lobbySlotRules.isFactionHidden(6));
        const std::vector<MapSlotRow> noMapSlots;
        const LobbySlotRules noRules(noMapSlots, playerTemplateIndexesMock);
        REQUIRE_FALSE(noRules.isFactionHidden(0));
    }
    REQUIRE(playerTemplateIndexesMock.calls.empty());
}

TEST_CASE("LobbySlotRules", "[allowsPlayerTemplate]") {
    const PlayerTemplateIndexesMock playerTemplateIndexesMock = makePlayerTemplateIndexesMock();
    std::vector<MapSlotRow> mapSlots = scriptedArmiesSlots();
    const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);

    SECTION("a map without rules: any faction, random and observers") {
        const std::vector<MapSlotRow> noMapSlots;
        const LobbySlotRules noRules(noMapSlots, playerTemplateIndexesMock);
        const Int playerTemplate = GENERATE(as<Int>{},
                                            PLAYERTEMPLATE_RANDOM,
                                            PLAYERTEMPLATE_OBSERVER,
                                            americaPlayerTemplate,
                                            bossPlayerTemplate);

        REQUIRE(noRules.allowsPlayerTemplate(4, playerTemplate));
        REQUIRE(playerTemplateIndexesMock.calls.empty());
    }

    SECTION("random: in a slot with a faction to choose and after the map's slots, not with a hidden faction") {
        REQUIRE(lobbySlotRules.allowsPlayerTemplate(1, PLAYERTEMPLATE_RANDOM));
        REQUIRE(lobbySlotRules.allowsPlayerTemplate(3, PLAYERTEMPLATE_RANDOM));
        REQUIRE_FALSE(lobbySlotRules.allowsPlayerTemplate(0, PLAYERTEMPLATE_RANDOM));
        REQUIRE(playerTemplateIndexesMock.calls.empty());
    }

    SECTION("an observer or a faction after the map's slots: no") {
        REQUIRE_FALSE(lobbySlotRules.allowsPlayerTemplate(1, PLAYERTEMPLATE_OBSERVER));
        REQUIRE_FALSE(lobbySlotRules.allowsPlayerTemplate(3, americaPlayerTemplate));
        REQUIRE(playerTemplateIndexesMock.calls.empty());
    }

    SECTION("a slot without a faction list: any faction") {
        mapSlots.at(1).factions.clear();

        REQUIRE(lobbySlotRules.allowsPlayerTemplate(1, bossPlayerTemplate));
        REQUIRE(playerTemplateIndexesMock.calls.empty());
    }

    SECTION("a faction of the slot's list") {
        REQUIRE(lobbySlotRules.allowsPlayerTemplate(1, chinaPlayerTemplate));
        const std::vector<IndexCall> expectedIndexCalls{FindPlayerTemplateIndexCall{"FactionAmerica"},
                                                        FindPlayerTemplateIndexCall{"FactionChina"}};
        REQUIRE(playerTemplateIndexesMock.calls == expectedIndexCalls);
    }

    SECTION("a faction not in the slot's list") {
        REQUIRE_FALSE(lobbySlotRules.allowsPlayerTemplate(1, bossPlayerTemplate));
        const std::vector<IndexCall> expectedIndexCalls{FindPlayerTemplateIndexCall{"FactionAmerica"},
                                                        FindPlayerTemplateIndexCall{"FactionChina"},
                                                        FindPlayerTemplateIndexCall{"FactionGLA"}};
        REQUIRE(playerTemplateIndexesMock.calls == expectedIndexCalls);
    }
}

TEST_CASE("LobbySlotRules", "[allowsTeam]") {
    const PlayerTemplateIndexesMock playerTemplateIndexesMock = makePlayerTemplateIndexesMock();
    std::vector<MapSlotRow> mapSlots = scriptedArmiesSlots();
    const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);
    const auto allowedTeams = [](const LobbySlotRules& rules, Int slotIndex) {
        std::vector<Int> teamNumbers;
        for (Int teamNumber = -1; teamNumber < MAX_SLOTS / 2; ++teamNumber) {
            if (rules.allowsTeam(slotIndex, teamNumber)) {
                teamNumbers.push_back(teamNumber);
            }
        }
        return teamNumbers;
    };

    SECTION("a map without rules, a slot without a team list: no team and every team") {
        const Int slotIndex = GENERATE(0, 1);
        mapSlots.at(1).teams.clear();
        const std::vector<MapSlotRow> noMapSlots;
        const LobbySlotRules noRules(noMapSlots, playerTemplateIndexesMock);

        REQUIRE(allowedTeams(slotIndex == 0 ? noRules : lobbySlotRules, slotIndex) == std::vector<Int>{-1, 0, 1, 2, 3});
    }

    SECTION("a slot after the map's: no team only") {
        REQUIRE(allowedTeams(lobbySlotRules, 3) == std::vector<Int>{-1});
    }

    SECTION("a slot with a team list: its teams, never no team") {
        REQUIRE(allowedTeams(lobbySlotRules, 0) == std::vector<Int>{0, 1});
        REQUIRE(allowedTeams(lobbySlotRules, 2) == std::vector<Int>{1});
    }
    REQUIRE(playerTemplateIndexesMock.calls.empty());
}

TEST_CASE("LobbySlotRules", "[allowsStartPosition]") {
    const PlayerTemplateIndexesMock playerTemplateIndexesMock = makePlayerTemplateIndexesMock();
    std::vector<MapSlotRow> mapSlots = scriptedArmiesSlots();
    const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);
    const auto allowedStartPositions = [](const LobbySlotRules& rules, Int slotIndex) {
        std::vector<Int> startPositions;
        for (Int startPosition = -1; startPosition < MAX_SLOTS; ++startPosition) {
            if (rules.allowsStartPosition(slotIndex, startPosition)) {
                startPositions.push_back(startPosition);
            }
        }
        return startPositions;
    };
    const std::vector<Int> everyStartPosition{-1, 0, 1, 2, 3, 4, 5, 6, 7};

    SECTION("a map without rules, a slot without a list: random and every start position") {
        const Int slotIndex = GENERATE(0, 1);
        mapSlots.at(1).startPositions.clear();
        const std::vector<MapSlotRow> noMapSlots;
        const LobbySlotRules noRules(noMapSlots, playerTemplateIndexesMock);

        REQUIRE(allowedStartPositions(slotIndex == 0 ? noRules : lobbySlotRules, slotIndex) == everyStartPosition);
    }

    SECTION("a slot after the map's, a slot that starts at none: random only") {
        REQUIRE(allowedStartPositions(lobbySlotRules, 4) == std::vector<Int>{-1});
        REQUIRE(allowedStartPositions(lobbySlotRules, 0) == std::vector<Int>{-1});
    }

    SECTION("a slot with a list: random and its start positions") {
        REQUIRE(allowedStartPositions(lobbySlotRules, 1) == std::vector<Int>{-1, 0, 1});
    }
    REQUIRE(playerTemplateIndexesMock.calls.empty());
}

TEST_CASE("LobbySlotRules", "[takesStartPosition]") {
    const PlayerTemplateIndexesMock playerTemplateIndexesMock = makePlayerTemplateIndexesMock();
    std::vector<MapSlotRow> mapSlots = scriptedArmiesSlots();
    const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);

    SECTION("a slot that starts at none takes none") {
        REQUIRE_FALSE(lobbySlotRules.takesStartPosition(0));
    }

    SECTION("any other slot takes one, also of a map without rules") {
        REQUIRE(lobbySlotRules.takesStartPosition(1));
        REQUIRE(lobbySlotRules.takesStartPosition(5));
        const std::vector<MapSlotRow> noMapSlots;
        const LobbySlotRules noRules(noMapSlots, playerTemplateIndexesMock);
        REQUIRE(noRules.takesStartPosition(0));
    }
    REQUIRE(playerTemplateIndexesMock.calls.empty());
}

TEST_CASE("LobbySlotRules", "[givesStartingObjects]") {
    const PlayerTemplateIndexesMock playerTemplateIndexesMock = makePlayerTemplateIndexesMock();
    std::vector<MapSlotRow> mapSlots = scriptedArmiesSlots();
    const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);

    SECTION("a slot whose starting objects are none gets none") {
        REQUIRE_FALSE(lobbySlotRules.givesStartingObjects(0));
    }

    SECTION("a slot of the faction's starting objects gets them") {
        REQUIRE(lobbySlotRules.givesStartingObjects(1));
        REQUIRE(lobbySlotRules.givesStartingObjects(2));
    }

    SECTION("a slot after the map's and any slot of a map without rules get them, as always") {
        REQUIRE(lobbySlotRules.givesStartingObjects(5));
        const std::vector<MapSlotRow> noMapSlots;
        const LobbySlotRules noRules(noMapSlots, playerTemplateIndexesMock);
        REQUIRE(noRules.givesStartingObjects(0));
    }
    REQUIRE(playerTemplateIndexesMock.calls.empty());
}

TEST_CASE("LobbySlotRules", "[findStartingMoney]") {
    const PlayerTemplateIndexesMock playerTemplateIndexesMock = makePlayerTemplateIndexesMock();
    std::vector<MapSlotRow> mapSlots = scriptedArmiesSlots();
    mapSlots.at(0).startingMoney = "0";
    mapSlots.at(1).startingMoney = "7000";
    mapSlots.at(2).startingMoney = "2147483647";
    const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);

    SECTION("a slot with the map's starting money gets it, nothing too") {
        REQUIRE(lobbySlotRules.findStartingMoney(0) == std::optional<UnsignedInt>(0));
        REQUIRE(lobbySlotRules.findStartingMoney(1) == std::optional<UnsignedInt>(7000));
        REQUIRE(lobbySlotRules.findStartingMoney(2) == std::optional<UnsignedInt>(2147483647));
    }

    SECTION("a slot without a number gets the lobby's") {
        std::vector<MapSlotRow> lobbyMoneySlots = scriptedArmiesSlots();
        lobbyMoneySlots.at(1).startingMoney = "lots";
        const LobbySlotRules lobbyMoney(lobbyMoneySlots, playerTemplateIndexesMock);
        const Int slotIndex = GENERATE(0, 1, 2);
        REQUIRE(lobbyMoney.findStartingMoney(slotIndex) == std::nullopt);
    }

    SECTION("a slot after the map's and any slot of a map without rules get the lobby's, as always") {
        REQUIRE(lobbySlotRules.findStartingMoney(5) == std::nullopt);
        REQUIRE(lobbySlotRules.findStartingMoney(-1) == std::nullopt);
        const std::vector<MapSlotRow> noMapSlots;
        const LobbySlotRules noRules(noMapSlots, playerTemplateIndexesMock);
        REQUIRE(noRules.findStartingMoney(0) == std::nullopt);
    }
    REQUIRE(playerTemplateIndexesMock.calls.empty());
}

TEST_CASE("LobbySlotRules", "[findSetupProblem]") {
    PlayerTemplateIndexesMock playerTemplateIndexesMock = makePlayerTemplateIndexesMock();
    LobbySlotsMock lobbySlotsMock = scriptedArmiesLobbySlotsMock();
    std::vector<MapSlotRow> mapSlots = scriptedArmiesSlots();
    const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);
    // What findSetupProblem reads of an occupied slot of the scripted armies map before it moves on.
    const auto occupiedSlotCalls = [](Int slotIndex) {
        return std::vector<Call>{GetStateCall{slotIndex},
                                 GetPlayerTemplateCall{slotIndex},
                                 GetTeamNumberCall{slotIndex},
                                 GetStartPositionCall{slotIndex}};
    };
    const auto append = [](std::vector<Call>& calls, const std::vector<Call>& more) {
        calls.insert(calls.end(), more.begin(), more.end());
    };

    SECTION("a map without rules: no problem, no call") {
        const std::vector<MapSlotRow> noMapSlots;
        const LobbySlotRules noRules(noMapSlots, playerTemplateIndexesMock);

        REQUIRE_FALSE(noRules.findSetupProblem(lobbySlotsMock).has_value());
        REQUIRE(lobbySlotsMock.calls.empty());
        REQUIRE(playerTemplateIndexesMock.calls.empty());
    }

    SECTION("a setup within the rules: no problem") {
        REQUIRE_FALSE(lobbySlotRules.findSetupProblem(lobbySlotsMock).has_value());

        std::vector<Call> expectedCalls{HasDedicatedHostCall{}};
        append(expectedCalls, occupiedSlotCalls(0));
        append(expectedCalls, occupiedSlotCalls(1));
        append(expectedCalls, occupiedSlotCalls(2));
        appendGetStateCalls(expectedCalls, 3);
        REQUIRE(lobbySlotsMock.calls == expectedCalls);
        const std::vector<IndexCall> expectedIndexCalls{FindPlayerTemplateIndexCall{"FactionAmerica"},
                                                        FindPlayerTemplateIndexCall{"FactionAmerica"},
                                                        FindPlayerTemplateIndexCall{"FactionChina"},
                                                        FindPlayerTemplateIndexCall{"FactionAmerica"},
                                                        FindPlayerTemplateIndexCall{"FactionChina"},
                                                        FindPlayerTemplateIndexCall{"FactionGLA"}};
        REQUIRE(playerTemplateIndexesMock.calls == expectedIndexCalls);
    }

    SECTION("the lobby cannot host the rules: its problem first") {
        lobbySlotsMock.dedicatedHost = TRUE;

        REQUIRE(lobbySlotRules.findSetupProblem(lobbySlotsMock) ==
                "A dedicated host cannot host a map with slot rules.");
        REQUIRE(lobbySlotsMock.calls == std::vector<Call>{HasDedicatedHostCall{}});
        REQUIRE(playerTemplateIndexesMock.calls.empty());
    }

    SECTION("a player in a slot after the map's") {
        lobbySlotsMock.states.at(5) = SLOT_EASY_AI;

        REQUIRE(lobbySlotRules.findSetupProblem(lobbySlotsMock) == "The map has 3 slots; slot 6 must stay closed.");
        std::vector<Call> expectedCalls{HasDedicatedHostCall{}};
        append(expectedCalls, occupiedSlotCalls(0));
        append(expectedCalls, occupiedSlotCalls(1));
        append(expectedCalls, occupiedSlotCalls(2));
        expectedCalls.insert(expectedCalls.end(), {GetStateCall{3}, GetStateCall{4}, GetStateCall{5}});
        REQUIRE(lobbySlotsMock.calls == expectedCalls);
    }

    SECTION("a state the slot does not offer") {
        const auto [slotIndex, slotState, difficultyLocked, controllerLocked, problem] =
            GENERATE(std::tuple(1, SLOT_PLAYER, false, true, std::string("The map's slot 2 must be a computer.")),
                     std::tuple(1,
                                SLOT_EASY_AI,
                                true,
                                true,
                                std::string("The map's slot 2 must be a computer of medium difficulty.")),
                     std::tuple(1,
                                SLOT_EASY_AI,
                                true,
                                false,
                                std::string("The map's slot 2 takes a computer of medium difficulty only.")),
                     std::tuple(0, SLOT_BRUTAL_AI, false, true, std::string("The map's slot 1 is for a human.")),
                     std::tuple(0, SLOT_CLOSED, false, true, std::string("The map's slot 1 cannot be closed.")));
        lobbySlotsMock.states.at(slotIndex) = slotState;
        mapSlots.at(1).difficultyLocked = difficultyLocked;
        mapSlots.at(1).controllerLocked = controllerLocked;

        REQUIRE(lobbySlotRules.findSetupProblem(lobbySlotsMock) == problem);
        std::vector<Call> expectedCalls{HasDedicatedHostCall{}};
        if (slotIndex == 1) {
            append(expectedCalls, occupiedSlotCalls(0));
        }
        expectedCalls.push_back(GetStateCall{slotIndex});
        REQUIRE(lobbySlotsMock.calls == expectedCalls);
    }

    SECTION("a faction the slot does not offer") {
        lobbySlotsMock.playerTemplates.at(0) = chinaPlayerTemplate;

        REQUIRE(lobbySlotRules.findSetupProblem(lobbySlotsMock) == "The map's slot 1 does not offer this faction.");
        const std::vector<Call> expectedCalls{HasDedicatedHostCall{}, GetStateCall{0}, GetPlayerTemplateCall{0}};
        REQUIRE(lobbySlotsMock.calls == expectedCalls);
        REQUIRE(playerTemplateIndexesMock.calls ==
                std::vector<IndexCall>{FindPlayerTemplateIndexCall{"FactionAmerica"}});
    }

    SECTION("no team, or a team the slot does not offer") {
        const auto [teamNumber, problem] =
            GENERATE(std::pair(-1, std::string("The map's slot 1 must be in a team.")),
                     std::pair(2, std::string("The map's slot 1 does not offer team 3.")));
        lobbySlotsMock.teamNumbers.at(0) = teamNumber;

        REQUIRE(lobbySlotRules.findSetupProblem(lobbySlotsMock) == problem);
        const std::vector<Call> expectedCalls{HasDedicatedHostCall{},
                                              GetStateCall{0},
                                              GetPlayerTemplateCall{0},
                                              GetTeamNumberCall{0}};
        REQUIRE(lobbySlotsMock.calls == expectedCalls);
    }

    SECTION("a start position the slot does not offer") {
        lobbySlotsMock.startPositions.at(0) = 2;

        REQUIRE(lobbySlotRules.findSetupProblem(lobbySlotsMock) == "The map's slot 1 does not offer start position 3.");
        REQUIRE(lobbySlotsMock.calls == [&] {
            std::vector<Call> expectedCalls{HasDedicatedHostCall{}};
            append(expectedCalls, occupiedSlotCalls(0));
            return expectedCalls;
        }());
    }
}
