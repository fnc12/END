#include "end_map/slot_rules_checker.h"

#include "end_map/map_rule_names.h"
#include "end_map/slot_rule_values.h"
#include "end_map/victory_rule.h"

#include <algorithm>
#include <array>

namespace end_map {

    std::optional<std::string> SlotRulesChecker::check(const MapContent& mapContent) const {
        if (std::int64_t(mapContent.mapSlots.size()) > SlotRuleValues::maximumSlots) {
            return "map_slots: " + std::to_string(mapContent.mapSlots.size()) + " slots, the lobby has " +
                   std::to_string(SlotRuleValues::maximumSlots);
        }
        std::int64_t expectedPosition = 0;
        for (const auto& mapSlotRow: mapContent.mapSlots) {
            if (mapSlotRow.position != expectedPosition) {
                return "map_slots: position " + std::to_string(mapSlotRow.position) + " where " +
                       std::to_string(expectedPosition) + " should be (positions 0.. without gaps)";
            }
            ++expectedPosition;
            if (auto problem = this->checkSlot(mapSlotRow)) {
                return "map_slots: slot " + std::to_string(mapSlotRow.position) + ": " + *problem;
            }
        }
        if (auto problem = this->checkMapRules(mapContent)) {
            return problem;
        }
        return this->checkSlotsTogether(mapContent);
    }

    std::optional<std::string> SlotRulesChecker::checkMapRules(const MapContent& mapContent) const {
        const std::string* previousKey = nullptr;
        for (const auto& mapRuleRow: mapContent.mapRules) {
            if (previousKey && !(*previousKey < mapRuleRow.key)) {
                return "map_rules: names not strictly increasing";
            }
            previousKey = &mapRuleRow.key;
            if (auto problem = this->checkMapRule(mapRuleRow)) {
                return problem;
            }
        }
        return std::nullopt;
    }

    std::optional<std::string> SlotRulesChecker::checkMapRule(const MapRuleRow& mapRuleRow) const {
        if (mapRuleRow.key == MapRuleNames::victory) {
            if (mapRuleRow.value != MapRuleNames::engineVictory && mapRuleRow.value != MapRuleNames::triggersVictory) {
                return "map_rules: victory '" + mapRuleRow.value + "' is neither " +
                       std::string(MapRuleNames::engineVictory) + " nor " + std::string(MapRuleNames::triggersVictory);
            }
            return std::nullopt;
        }
        if (mapRuleRow.key == MapRuleNames::generalPowers) {
            if (mapRuleRow.value != MapRuleNames::generalPowersOn &&
                mapRuleRow.value != MapRuleNames::generalPowersOff) {
                return "map_rules: general_powers '" + mapRuleRow.value + "' is neither " +
                       std::string(MapRuleNames::generalPowersOn) + " nor " +
                       std::string(MapRuleNames::generalPowersOff);
            }
            return std::nullopt;
        }
        if (mapRuleRow.key == MapRuleNames::radar) {
            if (mapRuleRow.value != MapRuleNames::radarNormal && mapRuleRow.value != MapRuleNames::radarOn) {
                return "map_rules: radar '" + mapRuleRow.value + "' is neither " +
                       std::string(MapRuleNames::radarNormal) + " nor " + std::string(MapRuleNames::radarOn);
            }
            return std::nullopt;
        }
        return "map_rules: unknown rule '" + mapRuleRow.key + "'";
    }

    std::optional<std::string> SlotRulesChecker::checkSlot(const MapSlotRow& mapSlotRow) const {
        constexpr std::array<std::string_view, 4> controllers{SlotRuleValues::humanController,
                                                              SlotRuleValues::computerController,
                                                              SlotRuleValues::mapController,
                                                              SlotRuleValues::anyController};
        if (std::find(controllers.begin(), controllers.end(), mapSlotRow.controller) == controllers.end()) {
            return "unknown controller '" + mapSlotRow.controller + "'";
        }
        if (auto problem = this->checkFactions(mapSlotRow.factions)) {
            return problem;
        }
        if (mapSlotRow.factionHidden && mapSlotRow.factions.empty()) {
            return "a hidden faction needs the factions the map gives the slot";
        }
        constexpr std::array<std::string_view, 4> difficulties{std::string_view(),
                                                               SlotRuleValues::easyDifficulty,
                                                               SlotRuleValues::mediumDifficulty,
                                                               SlotRuleValues::hardDifficulty};
        if (std::find(difficulties.begin(), difficulties.end(), mapSlotRow.difficulty) == difficulties.end()) {
            return "unknown difficulty '" + mapSlotRow.difficulty + "'";
        }
        if (mapSlotRow.controller == SlotRuleValues::humanController &&
            (!mapSlotRow.difficulty.empty() || mapSlotRow.difficultyLocked)) {
            return "a human slot has no difficulty";
        }
        if (mapSlotRow.difficultyLocked && mapSlotRow.difficulty.empty()) {
            return "a locked difficulty needs its value";
        }
        if (mapSlotRow.startPositions != SlotRuleValues::noStartPosition) {
            if (auto problem = this->checkNumbers("start_positions",
                                                  mapSlotRow.startPositions,
                                                  SlotRuleValues::maximumStartPosition)) {
                return problem;
            }
        }
        if (auto problem = this->checkNumbers("teams", mapSlotRow.teams, SlotRuleValues::maximumTeam)) {
            return problem;
        }
        if (mapSlotRow.startingObjects != SlotRuleValues::factionStartingObjects &&
            mapSlotRow.startingObjects != SlotRuleValues::noStartingObjects) {
            return "unknown starting_objects '" + mapSlotRow.startingObjects + "'";
        }
        return this->checkStartingMoney(mapSlotRow.startingMoney);
    }

    std::optional<std::string> SlotRulesChecker::checkSlotsTogether(const MapContent& mapContent) const {
        if (mapContent.mapSlots.empty()) {
            return std::nullopt;
        }
        const bool humanCanPlay =
            std::any_of(mapContent.mapSlots.begin(), mapContent.mapSlots.end(), [](const MapSlotRow& mapSlotRow) {
                return mapSlotRow.controller == SlotRuleValues::humanController ||
                       mapSlotRow.controller == SlotRuleValues::anyController;
            });
        if (!humanCanPlay) {
            return "map_slots: no slot a human may take";
        }
        // The lobbies seat the local player of a skirmish and the host of a network game in slot 0.
        const auto& firstSlotController = mapContent.mapSlots.front().controller;
        if (firstSlotController != SlotRuleValues::humanController &&
            firstSlotController != SlotRuleValues::anyController) {
            return "map_slots: slot 0 is the host's, so a human must be able to take it";
        }
        // A list of one number (no separator) is the only start position the slot may take.
        const auto isOneNumber = [](std::string_view numbers) {
            return !numbers.empty() && numbers != SlotRuleValues::noStartPosition &&
                   numbers.find(SlotRuleValues::listSeparator) == std::string_view::npos;
        };
        for (std::size_t index = 0; index < mapContent.mapSlots.size(); ++index) {
            const auto& mapSlotRow = mapContent.mapSlots.at(index);
            if (!isOneNumber(mapSlotRow.startPositions)) {
                continue;
            }
            for (std::size_t otherIndex = index + 1; otherIndex < mapContent.mapSlots.size(); ++otherIndex) {
                const auto& otherMapSlotRow = mapContent.mapSlots.at(otherIndex);
                if (otherMapSlotRow.startPositions == mapSlotRow.startPositions) {
                    return "map_slots: slots " + std::to_string(mapSlotRow.position) + " and " +
                           std::to_string(otherMapSlotRow.position) + " must both take start position " +
                           mapSlotRow.startPositions;
                }
            }
        }
        if (this->isVictoryByEngine(mapContent)) {
            const auto& firstTeams = mapContent.mapSlots.front().teams;
            const bool oneTeam =
                isOneNumber(firstTeams) &&
                std::all_of(mapContent.mapSlots.begin(), mapContent.mapSlots.end(), [&](const MapSlotRow& mapSlotRow) {
                    return mapSlotRow.teams == firstTeams;
                });
            if (oneTeam) {
                return "map_slots: every slot is in team " + firstTeams +
                       ", so with the engine's victory the game ends as it starts";
            }
        }
        return std::nullopt;
    }

    std::optional<std::string> SlotRulesChecker::checkFactions(std::string_view factions) const {
        if (factions.empty()) {
            return std::nullopt;
        }
        std::size_t start = 0;
        while (true) {
            std::size_t end = factions.find(SlotRuleValues::listSeparator, start);
            if (end == std::string_view::npos) {
                end = factions.size();
            }
            const std::string_view faction = factions.substr(start, end - start);
            if (faction.empty()) {
                return std::string("factions: an empty name");
            }
            const bool nameCharacters = std::all_of(faction.begin(), faction.end(), [](char character) {
                return (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z') ||
                       (character >= '0' && character <= '9') || character == '_';
            });
            if (!nameCharacters) {
                return "factions: '" + std::string(faction) + "' is not a faction name";
            }
            // Each name once: an earlier one equal to it.
            std::size_t earlierStart = 0;
            while (earlierStart < start) {
                std::size_t earlierEnd = factions.find(SlotRuleValues::listSeparator, earlierStart);
                if (factions.substr(earlierStart, earlierEnd - earlierStart) == faction) {
                    return "factions: '" + std::string(faction) + "' twice";
                }
                earlierStart = earlierEnd + 1;
            }
            if (end == factions.size()) {
                return std::nullopt;
            }
            start = end + 1;
        }
    }

    std::optional<std::string>
    SlotRulesChecker::checkNumbers(std::string_view column, std::string_view numbers, std::int64_t maximum) const {
        if (numbers.empty()) {
            return std::nullopt;
        }
        const auto problem = [&] {
            return std::string(column) + ": '" + std::string(numbers) + "' is not numbers from 1 to " +
                   std::to_string(maximum) + " in increasing order, separated by '" +
                   std::string(1, SlotRuleValues::listSeparator) + "'";
        };
        std::int64_t previous = 0;
        std::size_t start = 0;
        while (true) {
            std::size_t end = numbers.find(SlotRuleValues::listSeparator, start);
            if (end == std::string_view::npos) {
                end = numbers.size();
            }
            const std::string_view number = numbers.substr(start, end - start);
            // One or two digits are enough for every maximum, and no leading zero.
            if (number.empty() || number.size() > 2 || number.front() == '0' ||
                !std::all_of(number.begin(), number.end(), [](char character) {
                    return character >= '0' && character <= '9';
                })) {
                return problem();
            }
            std::int64_t value = 0;
            for (const char digit: number) {
                value = value * 10 + (digit - '0');
            }
            if (value <= previous || value > maximum) {
                return problem();
            }
            previous = value;
            if (end == numbers.size()) {
                return std::nullopt;
            }
            start = end + 1;
        }
    }

    std::optional<std::string> SlotRulesChecker::checkStartingMoney(std::string_view startingMoney) const {
        if (startingMoney.empty()) {
            return std::nullopt;
        }
        const auto problem = [&] {
            return "starting_money: '" + std::string(startingMoney) + "' is not a number from 0 to " +
                   std::to_string(SlotRuleValues::maximumStartingMoney);
        };
        const bool digits = std::all_of(startingMoney.begin(), startingMoney.end(), [](char character) {
            return character >= '0' && character <= '9';
        });
        // One number has one text: no leading zero, and no more digits than the maximum has.
        const std::size_t maximumDigits = std::to_string(SlotRuleValues::maximumStartingMoney).size();
        if (!digits || startingMoney.size() > maximumDigits ||
            (startingMoney.size() > 1 && startingMoney.front() == '0')) {
            return problem();
        }
        std::int64_t value = 0;
        for (const char digit: startingMoney) {
            value = value * 10 + (digit - '0');
        }
        if (value > SlotRuleValues::maximumStartingMoney) {
            return problem();
        }
        return std::nullopt;
    }

    bool SlotRulesChecker::isVictoryByEngine(const MapContent& mapContent) const {
        const VictoryRule victoryRule;
        return !victoryRule.isByTriggers(mapContent.mapRules);
    }
}
