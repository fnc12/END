// Copyright 2026 fnc12. GNU General Public License v3 or later.
// LobbySlotStateCycle with a map's slot rules (LobbySlotRules over map rows, PlayerTemplateIndexesMock): one test case
// per LobbySlotStateCycle function, a section per branch. What a right click on a slot's player list may pick: a
// computer's other difficulties, an empty slot's Open or Closed, nothing for a human, and only what the map offers.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "GameNetwork/LobbySlotRules.h"
#include "GameNetwork/LobbySlotStateCycle.h"
#include "end_map/slot_rule_values.h"

#include "PlayerTemplateIndexesMock.h"

#include <string>
#include <vector>

namespace {
    using end_map::MapSlotRow;
    using end_map::SlotRuleValues;

    const std::vector<SlotState> everyState{SLOT_OPEN,
                                            SLOT_CLOSED,
                                            SLOT_EASY_AI,
                                            SLOT_MED_AI,
                                            SLOT_BRUTAL_AI,
                                            SLOT_PLAYER};

    // The states a right click on the slot's list may pick from currentState, in the list's order.
    std::vector<SlotState>
    offeredStates(const LobbySlotStateCycle& lobbySlotStateCycle, Int slotIndex, SlotState currentState) {
        std::vector<SlotState> slotStates;
        for (const SlotState slotState: everyState) {
            if (lobbySlotStateCycle.offers(slotIndex, currentState, slotState)) {
                slotStates.push_back(slotState);
            }
        }
        return slotStates;
    }
}

TEST_CASE("LobbySlotStateCycle", "[offers]") {
    const PlayerTemplateIndexesMock playerTemplateIndexesMock;

    SECTION("a map without rules") {
        const std::vector<MapSlotRow> noMapSlots;
        const LobbySlotRules lobbySlotRules(noMapSlots, playerTemplateIndexesMock);
        const LobbySlotStateCycle lobbySlotStateCycle(lobbySlotRules);
        const Int slotIndex = GENERATE(1, 7);

        SECTION("a computer: Easy, Medium and Hard, never Open, Closed or a human") {
            const SlotState currentState = GENERATE(SLOT_EASY_AI, SLOT_MED_AI, SLOT_BRUTAL_AI);

            REQUIRE(offeredStates(lobbySlotStateCycle, slotIndex, currentState) ==
                    std::vector<SlotState>{SLOT_EASY_AI, SLOT_MED_AI, SLOT_BRUTAL_AI});
        }

        SECTION("an empty slot: Open and Closed, no computer") {
            const SlotState currentState = GENERATE(SLOT_OPEN, SLOT_CLOSED);

            REQUIRE(offeredStates(lobbySlotStateCycle, slotIndex, currentState) ==
                    std::vector<SlotState>{SLOT_OPEN, SLOT_CLOSED});
        }

        SECTION("a human: nothing") {
            REQUIRE(offeredStates(lobbySlotStateCycle, slotIndex, SLOT_PLAYER).empty());
        }
    }

    SECTION("a map with rules: only what it offers the slot") {
        MapSlotRow mapSlotRow;
        mapSlotRow.position = 0;
        mapSlotRow.startingObjects = std::string(SlotRuleValues::factionStartingObjects);
        mapSlotRow.controller = std::string(SlotRuleValues::computerController);
        mapSlotRow.controllerLocked = true;
        std::vector<MapSlotRow> mapSlots{mapSlotRow};
        const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);
        const LobbySlotStateCycle lobbySlotStateCycle(lobbySlotRules);

        SECTION("a locked computer: its difficulties") {
            REQUIRE(offeredStates(lobbySlotStateCycle, 0, SLOT_EASY_AI) ==
                    std::vector<SlotState>{SLOT_EASY_AI, SLOT_MED_AI, SLOT_BRUTAL_AI});
        }

        SECTION("a locked difficulty: only its own") {
            mapSlots.at(0).difficultyLocked = true;
            mapSlots.at(0).difficulty = std::string(SlotRuleValues::hardDifficulty);

            REQUIRE(offeredStates(lobbySlotStateCycle, 0, SLOT_BRUTAL_AI) == std::vector<SlotState>{SLOT_BRUTAL_AI});
        }

        SECTION("a slot after the map's: closed only") {
            REQUIRE(offeredStates(lobbySlotStateCycle, 1, SLOT_CLOSED) == std::vector<SlotState>{SLOT_CLOSED});
        }
    }
}
