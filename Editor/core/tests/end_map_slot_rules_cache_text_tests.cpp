// SlotRulesCacheText: a map's slot rules and map rules as lines of the game's map list cache (MapCache.ini). One test
// case per function, a section per branch; the round trip reads the lines as the game's INI reader does (a ';' starts
// a comment, the tokens are separated by spaces and '=').
#include "end_map/map_rule_names.h"
#include "end_map/slot_rule_values.h"
#include "end_map/slot_rules_cache_text.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace end_map;

namespace {
    // Two computer slots the map drives and one human slot without a start position: every column used.
    std::vector<MapSlotRow> everyColumnSlots() {
        std::vector<MapSlotRow> mapSlots;
        for (std::int64_t position = 0; position < 2; ++position) {
            MapSlotRow computerSlotRow;
            computerSlotRow.position = position;
            computerSlotRow.controller = std::string(SlotRuleValues::mapController);
            computerSlotRow.controllerLocked = true;
            computerSlotRow.factions = "FactionAmerica;FactionChina;FactionGLA";
            computerSlotRow.difficulty = std::string(SlotRuleValues::mediumDifficulty);
            computerSlotRow.difficultyLocked = true;
            computerSlotRow.startPositions = "1;2";
            computerSlotRow.teams = std::to_string(position + 1);
            computerSlotRow.startingObjects = std::string(SlotRuleValues::noStartingObjects);
            computerSlotRow.startingMoney = position == 0 ? "0" : "5000";
            mapSlots.push_back(std::move(computerSlotRow));
        }
        MapSlotRow humanSlotRow;
        humanSlotRow.position = 2;
        humanSlotRow.controller = std::string(SlotRuleValues::humanController);
        humanSlotRow.controllerLocked = true;
        humanSlotRow.factions = "FactionAmerica";
        humanSlotRow.factionHidden = true;
        humanSlotRow.startPositions = std::string(SlotRuleValues::noStartPosition);
        humanSlotRow.teams = "1;2";
        humanSlotRow.startingObjects = std::string(SlotRuleValues::noStartingObjects);
        mapSlots.push_back(std::move(humanSlotRow));
        return mapSlots;
    }

    // A slot as the lobby has always offered it: the empty texts.
    MapSlotRow anySlot() {
        MapSlotRow mapSlotRow;
        mapSlotRow.position = 0;
        mapSlotRow.controller = std::string(SlotRuleValues::anyController);
        mapSlotRow.startingObjects = std::string(SlotRuleValues::factionStartingObjects);
        return mapSlotRow;
    }

    std::vector<MapRuleRow> triggersVictory() {
        return {MapRuleRow{std::string(MapRuleNames::victory), std::string(MapRuleNames::triggersVictory)}};
    }

    std::vector<MapRuleRow> generalPowersOffAndTriggersVictory() {
        return {MapRuleRow{std::string(MapRuleNames::generalPowers), std::string(MapRuleNames::generalPowersOff)},
                MapRuleRow{std::string(MapRuleNames::victory), std::string(MapRuleNames::triggersVictory)}};
    }

    struct CacheField {
        std::string key;

        std::string value;

        bool operator==(const CacheField&) const = default;
    };

    // The fields of the lines as INI::initFromINI hands them to a field parser: each line up to its ';', its first
    // token the key, the other tokens the value (joined by one space, as the game's parser joins them).
    std::vector<CacheField> readAsIni(std::string_view text) {
        std::vector<CacheField> fields;
        while (!text.empty()) {
            const std::size_t lineEnd = text.find('\n');
            std::string_view line = text.substr(0, lineEnd);
            text = lineEnd == std::string_view::npos ? std::string_view() : text.substr(lineEnd + 1);
            line = line.substr(0, line.find(';'));
            std::vector<std::string> tokens;
            std::size_t start = line.find_first_not_of(" =");
            while (start != std::string_view::npos) {
                const std::size_t end = line.find_first_of(" =", start);
                tokens.emplace_back(line.substr(start, end == std::string_view::npos ? end : end - start));
                start = end == std::string_view::npos ? end : line.find_first_not_of(" =", end);
            }
            if (tokens.empty()) {
                continue;
            }
            CacheField field{tokens.at(0), ""};
            for (std::size_t index = 1; index < tokens.size(); ++index) {
                field.value += (index > 1 ? " " : "") + tokens.at(index);
            }
            fields.push_back(std::move(field));
        }
        return fields;
    }
}

TEST_CASE("SlotRulesCacheText", "[lines]") {
    const SlotRulesCacheText slotRulesCacheText;

    SECTION("a map without rules: only the line saying its rules were read") {
        CHECK(slotRulesCacheText.lines({}, {}) == "  slotRulesRead = yes\n");
    }

    SECTION("a map with rules: a line per slot, a line per rule, then the read line") {
        const std::vector<MapSlotRow> mapSlots = everyColumnSlots();

        const std::string text = slotRulesCacheText.lines(mapSlots, generalPowersOffAndTriggersVictory());

        CHECK(text == "  mapSlot = 0 map yes FactionAmerica,FactionChina,FactionGLA no medium yes 1,2 1 none 0\n"
                      "  mapSlot = 1 map yes FactionAmerica,FactionChina,FactionGLA no medium yes 1,2 2 none 5000\n"
                      "  mapSlot = 2 human yes FactionAmerica yes - no none 1,2 none -\n"
                      "  mapRule = general_powers off\n"
                      "  mapRule = victory triggers\n"
                      "  slotRulesRead = yes\n");
    }
}

TEST_CASE("SlotRulesCacheText", "[slotValue]") {
    const SlotRulesCacheText slotRulesCacheText;

    SECTION("empty texts are written as '-', flags as yes and no") {
        CHECK(slotRulesCacheText.slotValue(anySlot()) == "0 any no - no - no - - faction -");
    }

    SECTION("the lists' ';' is written as ',' (a ';' starts an INI comment)") {
        const MapSlotRow mapSlotRow = everyColumnSlots().at(2);

        const std::string value = slotRulesCacheText.slotValue(mapSlotRow);

        CHECK(value == "2 human yes FactionAmerica yes - no none 1,2 none -");
        CHECK(value.find(';') == std::string::npos);
    }

    SECTION("the starting money is the last column") {
        CHECK(slotRulesCacheText.slotValue(everyColumnSlots().at(0)) ==
              "0 map yes FactionAmerica,FactionChina,FactionGLA no medium yes 1,2 1 none 0");
    }
}

TEST_CASE("SlotRulesCacheText", "[readSlot]") {
    const SlotRulesCacheText slotRulesCacheText;

    SECTION("a value slotValue wrote gives the slot back") {
        const MapSlotRow mapSlotRow =
            GENERATE(anySlot(), everyColumnSlots().at(0), everyColumnSlots().at(1), everyColumnSlots().at(2));

        CHECK(slotRulesCacheText.readSlot(slotRulesCacheText.slotValue(mapSlotRow)) == mapSlotRow);
    }

    SECTION("runs of spaces between the columns are one separator") {
        CHECK(slotRulesCacheText.readSlot("  0  any no - no  -  no - - faction  - ") == anySlot());
    }

    SECTION("another number of columns: nothing") {
        // A line of a build before the starting money (one column less) too: the map is read again.
        const std::string_view value = GENERATE(std::string_view(""),
                                                std::string_view("0 any no - no - no - -"),
                                                std::string_view("0 any no - no - no - - faction"),
                                                std::string_view("0 any no - no - no - - faction - extra"));

        CHECK(slotRulesCacheText.readSlot(value) == std::nullopt);
    }

    SECTION("a position that is not a number from 0: nothing") {
        const std::string_view value = GENERATE(std::string_view("x any no - no - no - - faction -"),
                                                std::string_view("1x any no - no - no - - faction -"),
                                                std::string_view("-1 any no - no - no - - faction -"));

        CHECK(slotRulesCacheText.readSlot(value) == std::nullopt);
    }

    SECTION("a flag that is neither yes nor no: nothing") {
        const std::string_view value = GENERATE(std::string_view("0 any true - no - no - - faction -"),
                                                std::string_view("0 any no - 1 - no - - faction -"),
                                                std::string_view("0 any no - no - - - - faction -"));

        CHECK(slotRulesCacheText.readSlot(value) == std::nullopt);
    }
}

TEST_CASE("SlotRulesCacheText", "[ruleValue]") {
    const SlotRulesCacheText slotRulesCacheText;

    SECTION("the key and the value") {
        CHECK(slotRulesCacheText.ruleValue(triggersVictory().at(0)) == "victory triggers");
    }

    SECTION("an empty value is written as '-'") {
        CHECK(slotRulesCacheText.ruleValue(MapRuleRow{"victory", ""}) == "victory -");
    }
}

TEST_CASE("SlotRulesCacheText", "[readRule]") {
    const SlotRulesCacheText slotRulesCacheText;

    SECTION("a value ruleValue wrote gives the rule back") {
        const MapRuleRow mapRuleRow = GENERATE(MapRuleRow{"victory", "triggers"}, MapRuleRow{"victory", ""});

        CHECK(slotRulesCacheText.readRule(slotRulesCacheText.ruleValue(mapRuleRow)) == mapRuleRow);
    }

    SECTION("another number of columns: nothing") {
        const std::string_view value =
            GENERATE(std::string_view(""), std::string_view("victory"), std::string_view("victory triggers extra"));

        CHECK(slotRulesCacheText.readRule(value) == std::nullopt);
    }
}

// The unique scenario the per-function cases do not cover: the whole entry written and read back through the INI's
// way of reading a line, for a map with rules and one without.
TEST_CASE("SlotRulesCacheText", "[roundTrip]") {
    const SlotRulesCacheText slotRulesCacheText;
    const auto [mapSlots, mapRules] = GENERATE(std::pair(everyColumnSlots(), generalPowersOffAndTriggersVictory()),
                                               std::pair(everyColumnSlots(), triggersVictory()),
                                               std::pair(std::vector<MapSlotRow>{anySlot()}, std::vector<MapRuleRow>{}),
                                               std::pair(std::vector<MapSlotRow>{}, std::vector<MapRuleRow>{}));

    const std::vector<CacheField> fields = readAsIni(slotRulesCacheText.lines(mapSlots, mapRules));

    std::vector<MapSlotRow> readSlots;
    std::vector<MapRuleRow> readRules;
    std::vector<CacheField> readFields;
    for (const CacheField& field: fields) {
        if (field.key == SlotRulesCacheText::slotKey) {
            const std::optional<MapSlotRow> mapSlotRow = slotRulesCacheText.readSlot(field.value);
            REQUIRE(mapSlotRow.has_value());
            readSlots.push_back(*mapSlotRow);
        } else if (field.key == SlotRulesCacheText::ruleKey) {
            const std::optional<MapRuleRow> mapRuleRow = slotRulesCacheText.readRule(field.value);
            REQUIRE(mapRuleRow.has_value());
            readRules.push_back(*mapRuleRow);
        } else {
            readFields.push_back(field);
        }
    }
    CHECK(readSlots == mapSlots);
    CHECK(readRules == mapRules);
    CHECK(readFields == std::vector<CacheField>{CacheField{"slotRulesRead", "yes"}});
}
