// The slot rules and map rules of an END map file (map_slots, map_rules): what SlotRulesChecker refuses, the format
// version they need (FormatVersionRule), the file round trip, the map's identity, and maps without them (or without
// the slots' starting money and the rules general_powers and radar) staying byte for byte what they were.
#include "end_map_fixtures.h"
#include "test_audio_writer.h"

#include "end_map/content_digester.h"
#include "end_map/end_map_reader.h"
#include "end_map/end_map_writer.h"
#include "end_map/format_version_rule.h"
#include "end_map/general_powers_rule.h"
#include "end_map/map_rule_names.h"
#include "end_map/radar_rule.h"
#include "end_map/sha256.h"
#include "end_map/slot_rule_values.h"
#include "end_map/slot_rules_checker.h"
#include "end_map/victory_rule.h"
#include "schema.h"
#include "temporary_folder.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

using namespace end_map;
using namespace end_map_tests;

namespace {
    MapSlotRow slotRow(std::int64_t position, std::string controller) {
        MapSlotRow mapSlotRow;
        mapSlotRow.position = position;
        mapSlotRow.controller = std::move(controller);
        mapSlotRow.startingObjects = std::string(SlotRuleValues::factionStartingObjects);
        return mapSlotRow;
    }

    // One human slot without a start position, then two computer slots the map drives: every column used. The
    // human comes first: the lobbies seat the host in slot 0.
    MapContent slotRulesContent() {
        MapContent mapContent = fullContent();
        MapSlotRow humanSlotRow = slotRow(0, std::string(SlotRuleValues::humanController));
        humanSlotRow.controllerLocked = true;
        humanSlotRow.factions = "FactionAmerica";
        humanSlotRow.factionHidden = true;
        humanSlotRow.startPositions = std::string(SlotRuleValues::noStartPosition);
        humanSlotRow.teams = "1;2";
        humanSlotRow.startingObjects = std::string(SlotRuleValues::noStartingObjects);
        mapContent.mapSlots.push_back(std::move(humanSlotRow));
        for (std::int64_t position = 1; position <= 2; ++position) {
            MapSlotRow computerSlotRow = slotRow(position, std::string(SlotRuleValues::mapController));
            computerSlotRow.controllerLocked = true;
            computerSlotRow.factions = "FactionAmerica;FactionChina;FactionGLA";
            computerSlotRow.difficulty = std::string(SlotRuleValues::mediumDifficulty);
            computerSlotRow.startPositions = "1;2";
            computerSlotRow.teams = std::to_string(position);
            computerSlotRow.startingObjects = std::string(SlotRuleValues::noStartingObjects);
            mapContent.mapSlots.push_back(std::move(computerSlotRow));
        }
        mapContent.mapRules.push_back(
            MapRuleRow{std::string(MapRuleNames::victory), std::string(MapRuleNames::triggersVictory)});
        FormatVersionRule().applyTo(mapContent);
        return mapContent;
    }

    // The slot rules content with what format version 4 brought: the human starts with 10000, the first computer
    // with nothing, the second with the lobby's money; no general's powers.
    MapContent startingMoneyContent() {
        MapContent mapContent = slotRulesContent();
        mapContent.mapSlots.at(0).startingMoney = "10000";
        mapContent.mapSlots.at(1).startingMoney = "0";
        mapContent.mapRules.insert(
            mapContent.mapRules.begin(),
            MapRuleRow{std::string(MapRuleNames::generalPowers), std::string(MapRuleNames::generalPowersOff)});
        FormatVersionRule().applyTo(mapContent);
        return mapContent;
    }

    // The starting money content with what format version 5 brought: every player's radar on from the start.
    MapContent radarContent() {
        MapContent mapContent = startingMoneyContent();
        mapContent.mapRules.insert(mapContent.mapRules.begin() + 1,
                                   MapRuleRow{std::string(MapRuleNames::radar), std::string(MapRuleNames::radarOn)});
        FormatVersionRule().applyTo(mapContent);
        return mapContent;
    }

    std::string written(const MapContent& mapContent) {
        return valueOf<std::string>(EndMapWriter().write(mapContent));
    }

    std::string sha256Hex(std::string_view bytes) {
        Sha256 sha256;
        sha256.add(bytes);
        ContentDigest contentDigest;
        contentDigest.sha256 = sha256.finish();
        return contentDigest.sha256Hex();
    }

    std::string readFile(const std::filesystem::path& path) {
        std::ifstream file(path, std::ios::binary);
        return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    }

    // A file of this content in a folder of this run's own, to be changed the way a hostile file is made.
    std::filesystem::path writtenFile(const end_editor_tests::TemporaryFolder& temporaryFolder,
                                      const std::string& name,
                                      const MapContent& mapContent) {
        const auto path = temporaryFolder.path() / name;
        std::filesystem::remove(path);
        REQUIRE_FALSE(EndMapWriter().writeFile(mapContent, path));
        return path;
    }

    std::optional<ReadError> readError(std::string bytes) {
        auto read = EndMapReader().read(std::move(bytes));
        if (auto* error = std::get_if<ReadError>(&read)) {
            INFO(error->message);
            return *error;
        }
        return std::nullopt;
    }
}

TEST_CASE("SlotRulesChecker", "[check]") {
    const SlotRulesChecker slotRulesChecker;
    MapContent mapContent = slotRulesContent();
    // The problem the changed content has, "" none.
    const auto problemOf = [&](const auto& change) {
        MapContent changedMapContent = mapContent;
        change(changedMapContent);
        return slotRulesChecker.check(changedMapContent).value_or(std::string());
    };

    SECTION("valid rules, and no rules at all") {
        CHECK_FALSE(slotRulesChecker.check(mapContent).has_value());
        CHECK_FALSE(slotRulesChecker.check(fullContent()).has_value());
        // Each column at its "as always" value.
        CHECK(problemOf([](MapContent& changed) {
                  changed.mapSlots = {slotRow(0, std::string(SlotRuleValues::anyController))};
                  changed.mapRules.clear();
              }).empty());
    }
    SECTION("more slots than the lobby has") {
        CHECK(problemOf([](MapContent& changed) {
                  changed.mapSlots.clear();
                  for (std::int64_t position = 0; position <= SlotRuleValues::maximumSlots; ++position) {
                      changed.mapSlots.push_back(slotRow(position, std::string(SlotRuleValues::anyController)));
                  }
              }).find("slots, the lobby has") != std::string::npos);
    }
    SECTION("positions with a gap or out of order") {
        CHECK(problemOf([](MapContent& changed) {
                  changed.mapSlots.at(0).position = 3;
              }).find("without gaps") != std::string::npos);
        CHECK(problemOf([](MapContent& changed) {
                  std::swap(changed.mapSlots.at(1), changed.mapSlots.at(2));
              }).find("without gaps") != std::string::npos);
    }
    SECTION("an unknown controller") {
        CHECK(problemOf([](MapContent& changed) {
                  changed.mapSlots.at(1).controller = "robot";
              }).find("unknown controller") != std::string::npos);
    }
    SECTION("factions that are not a list of names") {
        for (const std::string factions: {"FactionAmerica;",
                                          ";FactionChina",
                                          "FactionAmerica;;FactionGLA",
                                          "Faction America",
                                          "FactionAmerica,FactionChina",
                                          "Faction\xC3\x9F"}) {
            INFO(factions);
            CHECK(problemOf([&](MapContent& changed) {
                      changed.mapSlots.at(1).factions = factions;
                  }).find("factions") != std::string::npos);
        }
        CHECK(problemOf([](MapContent& changed) {
                  changed.mapSlots.at(1).factions = "FactionChina;FactionGLA;FactionChina";
              }).find("twice") != std::string::npos);
    }
    SECTION("a hidden faction the map does not give") {
        CHECK(problemOf([](MapContent& changed) {
                  changed.mapSlots.at(0).factions.clear();
              }).find("hidden faction") != std::string::npos);
    }
    SECTION("an unknown difficulty") {
        CHECK(problemOf([](MapContent& changed) {
                  changed.mapSlots.at(1).difficulty = "brutal";
              }).find("unknown difficulty") != std::string::npos);
    }
    SECTION("a human slot with a difficulty") {
        CHECK(problemOf([](MapContent& changed) {
                  changed.mapSlots.at(0).difficulty = std::string(SlotRuleValues::hardDifficulty);
              }).find("human slot has no difficulty") != std::string::npos);
        CHECK(problemOf([](MapContent& changed) {
                  changed.mapSlots.at(0).difficultyLocked = true;
              }).find("human slot has no difficulty") != std::string::npos);
    }
    SECTION("a locked difficulty without its value") {
        CHECK(problemOf([](MapContent& changed) {
                  changed.mapSlots.at(1).difficultyLocked = true;
                  changed.mapSlots.at(1).difficulty.clear();
              }).find("locked difficulty") != std::string::npos);
    }
    SECTION("start positions and teams that are not increasing numbers in range") {
        for (const std::string numbers: {"0", "9", "2;1", "1;1", "01", "1;", "a", "1;2;100", "none;1"}) {
            INFO(numbers);
            CHECK(problemOf([&](MapContent& changed) {
                      changed.mapSlots.at(1).startPositions = numbers;
                  }).find("start_positions") != std::string::npos);
        }
        for (const std::string numbers: {"5", "none", "2;1", "0"}) {
            INFO(numbers);
            CHECK(problemOf([&](MapContent& changed) {
                      changed.mapSlots.at(1).teams = numbers;
                  }).find("teams") != std::string::npos);
        }
        CHECK(problemOf([](MapContent& changed) {
                  changed.mapSlots.at(1).startPositions = "1;8";
                  changed.mapSlots.at(1).teams = "1;2;3;4";
              }).empty());
    }
    SECTION("unknown starting objects") {
        CHECK(problemOf([](MapContent& changed) {
                  changed.mapSlots.at(2).startingObjects.clear();
              }).find("starting_objects") != std::string::npos);
    }
    SECTION("starting money that is not a number from 0 to the most the engine holds") {
        for (const std::string startingMoney:
             {"-1", "01", "1e3", " 5", "5 ", "1.5", "2147483648", "99999999999", "x"}) {
            INFO(startingMoney);
            CHECK(problemOf([&](MapContent& changed) {
                      changed.mapSlots.at(1).startingMoney = startingMoney;
                  }).find("starting_money") != std::string::npos);
        }
        for (const std::string startingMoney: {"", "0", "5000", "2147483647"}) {
            INFO(startingMoney);
            CHECK(problemOf([&](MapContent& changed) {
                      changed.mapSlots.at(1).startingMoney = startingMoney;
                  }).empty());
        }
    }
    SECTION("no slot a human may take") {
        CHECK(problemOf([](MapContent& changed) {
                  changed.mapSlots.at(0).controller = std::string(SlotRuleValues::computerController);
              }).find("no slot a human may take") != std::string::npos);
        CHECK(problemOf([](MapContent& changed) {
                  changed.mapSlots.at(0).controller = std::string(SlotRuleValues::anyController);
              }).empty());
    }
    SECTION("a slot 0 no human may take") {
        for (const auto controller: {SlotRuleValues::computerController, SlotRuleValues::mapController}) {
            INFO(controller);
            CHECK(problemOf([&](MapContent& changed) {
                      changed.mapSlots.at(0).controller = std::string(controller);
                      changed.mapSlots.at(0).factionHidden = false;
                      changed.mapSlots.at(1).controller = std::string(SlotRuleValues::humanController);
                      changed.mapSlots.at(1).difficulty.clear();
                  }).find("slot 0 is the host's") != std::string::npos);
        }
        CHECK(problemOf([](MapContent& changed) {
                  changed.mapSlots.at(0).controller = std::string(SlotRuleValues::anyController);
              }).empty());
    }
    SECTION("two slots that must take the same start position") {
        CHECK(problemOf([](MapContent& changed) {
                  changed.mapSlots.at(1).startPositions = "2";
                  changed.mapSlots.at(2).startPositions = "2";
              }).find("must both take start position 2") != std::string::npos);
        CHECK(problemOf([](MapContent& changed) {
                  changed.mapSlots.at(1).startPositions = "1";
                  changed.mapSlots.at(2).startPositions = "2";
              }).empty());
    }
    SECTION("every slot in one team, with the engine's victory") {
        const auto oneTeam = [](MapContent& changed) {
            for (auto& mapSlotRow: changed.mapSlots) {
                mapSlotRow.teams = "1";
            }
        };
        // The map's triggers decide victory: it may.
        CHECK(problemOf(oneTeam).empty());
        CHECK(problemOf([&](MapContent& changed) {
                  oneTeam(changed);
                  changed.mapRules.at(0).value = std::string(MapRuleNames::engineVictory);
              }).find("ends as it starts") != std::string::npos);
        CHECK(problemOf([&](MapContent& changed) {
                  oneTeam(changed);
                  changed.mapRules.clear();
              }).find("ends as it starts") != std::string::npos);
    }
    SECTION("unknown map rules, values and order") {
        CHECK(problemOf([](MapContent& changed) {
                  changed.mapRules.at(0).key = "gravity";
              }).find("unknown rule") != std::string::npos);
        CHECK(problemOf([](MapContent& changed) {
                  changed.mapRules.at(0).value = "nobody";
              }).find("map_rules: victory") != std::string::npos);
        CHECK(problemOf([](MapContent& changed) {
                  changed.mapRules.push_back(changed.mapRules.at(0));
              }).find("strictly increasing") != std::string::npos);
    }
    SECTION("general_powers: on or off, before victory") {
        const auto withGeneralPowers = [](std::string value) {
            return [value](MapContent& changed) {
                changed.mapRules.insert(changed.mapRules.begin(),
                                        MapRuleRow{std::string(MapRuleNames::generalPowers), value});
            };
        };
        CHECK(problemOf(withGeneralPowers(std::string(MapRuleNames::generalPowersOff))).empty());
        CHECK(problemOf(withGeneralPowers(std::string(MapRuleNames::generalPowersOn))).empty());
        CHECK(problemOf(withGeneralPowers("none")).find("map_rules: general_powers") != std::string::npos);
        CHECK(problemOf([](MapContent& changed) {
                  changed.mapRules.push_back(MapRuleRow{std::string(MapRuleNames::generalPowers),
                                                        std::string(MapRuleNames::generalPowersOff)});
              }).find("strictly increasing") != std::string::npos);
    }
    SECTION("radar: normal or on, between general_powers and victory") {
        const auto withRadar = [](std::string value) {
            return [value](MapContent& changed) {
                changed.mapRules.insert(changed.mapRules.begin(), MapRuleRow{std::string(MapRuleNames::radar), value});
            };
        };
        CHECK(problemOf(withRadar(std::string(MapRuleNames::radarOn))).empty());
        CHECK(problemOf(withRadar(std::string(MapRuleNames::radarNormal))).empty());
        CHECK(problemOf(withRadar("off")).find("map_rules: radar") != std::string::npos);
        CHECK(problemOf([](MapContent& changed) {
                  changed.mapRules.push_back(
                      MapRuleRow{std::string(MapRuleNames::radar), std::string(MapRuleNames::radarOn)});
              }).find("strictly increasing") != std::string::npos);
    }
}

TEST_CASE("RadarRule", "[isOn]") {
    const RadarRule radarRule;
    SECTION("a map without map rules: the radar as always") {
        CHECK_FALSE(radarRule.isOn({}));
    }
    SECTION("radar = normal, or only other rules: as always") {
        const std::vector<MapRuleRow> normal{
            MapRuleRow{std::string(MapRuleNames::radar), std::string(MapRuleNames::radarNormal)}};
        CHECK_FALSE(radarRule.isOn(normal));
        const std::vector<MapRuleRow> otherRules{
            MapRuleRow{std::string(MapRuleNames::generalPowers), std::string(MapRuleNames::generalPowersOn)},
            MapRuleRow{std::string(MapRuleNames::victory), std::string(MapRuleNames::triggersVictory)}};
        CHECK_FALSE(radarRule.isOn(otherRules));
    }
    SECTION("radar = on: on") {
        const std::vector<MapRuleRow> mapRules{
            MapRuleRow{std::string(MapRuleNames::generalPowers), std::string(MapRuleNames::generalPowersOff)},
            MapRuleRow{std::string(MapRuleNames::radar), std::string(MapRuleNames::radarOn)},
            MapRuleRow{std::string(MapRuleNames::victory), std::string(MapRuleNames::triggersVictory)}};
        CHECK(radarRule.isOn(mapRules));
    }
}

TEST_CASE("GeneralPowersRule", "[areOff]") {
    const GeneralPowersRule generalPowersRule;
    SECTION("a map without map rules: the general's powers as always") {
        CHECK_FALSE(generalPowersRule.areOff({}));
    }
    SECTION("general_powers = on, or only another rule: on") {
        const std::vector<MapRuleRow> on{
            MapRuleRow{std::string(MapRuleNames::generalPowers), std::string(MapRuleNames::generalPowersOn)}};
        CHECK_FALSE(generalPowersRule.areOff(on));
        const std::vector<MapRuleRow> victoryOnly{
            MapRuleRow{std::string(MapRuleNames::victory), std::string(MapRuleNames::triggersVictory)}};
        CHECK_FALSE(generalPowersRule.areOff(victoryOnly));
    }
    SECTION("general_powers = off: off") {
        const std::vector<MapRuleRow> mapRules{
            MapRuleRow{std::string(MapRuleNames::generalPowers), std::string(MapRuleNames::generalPowersOff)},
            MapRuleRow{std::string(MapRuleNames::victory), std::string(MapRuleNames::triggersVictory)}};
        CHECK(generalPowersRule.areOff(mapRules));
    }
}

TEST_CASE("VictoryRule", "[isByTriggers]") {
    const VictoryRule victoryRule;
    SECTION("a map without map rules: victory by the engine") {
        CHECK_FALSE(victoryRule.isByTriggers({}));
    }
    SECTION("victory = engine: by the engine") {
        const std::vector<MapRuleRow> mapRules{
            MapRuleRow{std::string(MapRuleNames::victory), std::string(MapRuleNames::engineVictory)}};
        CHECK_FALSE(victoryRule.isByTriggers(mapRules));
    }
    SECTION("victory = triggers: by the map's triggers") {
        const std::vector<MapRuleRow> mapRules{
            MapRuleRow{std::string(MapRuleNames::victory), std::string(MapRuleNames::triggersVictory)}};
        CHECK(victoryRule.isByTriggers(mapRules));
    }
}

TEST_CASE("FormatVersionRule", "[requiredVersion]") {
    const FormatVersionRule formatVersionRule;
    SECTION("slot rules or map rules need version 3") {
        MapContent slotsOnly = slotRulesContent();
        slotsOnly.mapRules.clear();
        CHECK(formatVersionRule.requiredVersion(slotsOnly) == FormatVersionRule::slotRulesVersion);
        MapContent rulesOnly = slotRulesContent();
        rulesOnly.mapSlots.clear();
        CHECK(formatVersionRule.requiredVersion(rulesOnly) == FormatVersionRule::slotRulesVersion);
    }
    SECTION("with an animation feature too, still version 3") {
        MapContent mapContent = slotRulesContent();
        mapContent.mapIni.at(1).text = bytesOf("Object A\n  ExtendModule ModuleTag_01\n  End\nEnd\n");
        CHECK(formatVersionRule.requiredVersion(mapContent) == FormatVersionRule::slotRulesVersion);
    }
    SECTION("a slot's starting money or the rule general_powers need version 4") {
        CHECK(formatVersionRule.requiredVersion(startingMoneyContent()) ==
              FormatVersionRule::startingMoneyAndGeneralPowersVersion);
        MapContent startingMoneyOnly = slotRulesContent();
        startingMoneyOnly.mapSlots.at(2).startingMoney = "0";
        CHECK(formatVersionRule.requiredVersion(startingMoneyOnly) ==
              FormatVersionRule::startingMoneyAndGeneralPowersVersion);
        MapContent generalPowersOnly = fullContent();
        generalPowersOnly.mapRules.push_back(
            MapRuleRow{std::string(MapRuleNames::generalPowers), std::string(MapRuleNames::generalPowersOn)});
        CHECK(formatVersionRule.requiredVersion(generalPowersOnly) ==
              FormatVersionRule::startingMoneyAndGeneralPowersVersion);
    }
    SECTION("the rule radar needs version 5, with either value, alone or with version 4's") {
        CHECK(formatVersionRule.requiredVersion(radarContent()) == FormatVersionRule::radarVersion);
        const std::string value = GENERATE(std::string(MapRuleNames::radarNormal), std::string(MapRuleNames::radarOn));
        MapContent radarOnly = fullContent();
        radarOnly.mapRules.push_back(MapRuleRow{std::string(MapRuleNames::radar), value});
        CHECK(formatVersionRule.requiredVersion(radarOnly) == FormatVersionRule::radarVersion);
    }
    SECTION("a map's own audio file needs version 6, above every other version's feature") {
        MapContent mapContent = radarContent();
        mapContent.mapFiles.insert(mapContent.mapFiles.begin() + 1,
                                   MapFileRow{"audio/sounds/BurtonRespawn.wav", bytesOf(end_editor_tests::waveFile())});
        CHECK(formatVersionRule.requiredVersion(mapContent) == FormatVersionRule::mapAudioVersion);
    }
    SECTION("without them, as before") {
        CHECK(formatVersionRule.requiredVersion(fullContent()) == Format::firstVersion);
    }
}

TEST_CASE("FormatVersionRule", "[minimumEndVersion]") {
    const FormatVersionRule formatVersionRule;
    CHECK(formatVersionRule.minimumEndVersion(FormatVersionRule::slotRulesVersion) == "0.1.7");
    CHECK(formatVersionRule.minimumEndVersion(FormatVersionRule::startingMoneyAndGeneralPowersVersion) == "0.1.7");
    CHECK(formatVersionRule.minimumEndVersion(FormatVersionRule::radarVersion) == "0.1.7");
    CHECK(formatVersionRule.minimumEndVersion(FormatVersionRule::mapAudioVersion) == "0.1.7");
    CHECK(formatVersionRule.minimumEndVersion(FormatVersionRule::mapAudioVersion + 1).empty());
    CHECK(Format::version == FormatVersionRule::mapAudioVersion);
}

TEST_CASE("EndMap slot rules: written, read back as the same content, the same bytes every time") {
    const MapContent mapContent = slotRulesContent();
    CHECK(mapContent.mapInfo.formatVersion == FormatVersionRule::slotRulesVersion);
    CHECK(mapContent.mapInfo.minimumEndVersion == "0.1.7");
    const std::string bytes = written(mapContent);
    CHECK(std::uint8_t(bytes.at(63)) == FormatVersionRule::slotRulesVersion);
    CHECK(valueOf<MapContent>(EndMapReader().read(bytes)) == mapContent);
    CHECK(written(mapContent) == bytes);
    // Only map rules, only slot rules.
    MapContent rulesOnly = slotRulesContent();
    rulesOnly.mapSlots.clear();
    CHECK(valueOf<MapContent>(EndMapReader().read(written(rulesOnly))) == rulesOnly);
    MapContent slotsOnly = slotRulesContent();
    slotsOnly.mapRules.clear();
    slotsOnly.mapSlots.at(1).teams = "1;2";
    CHECK(valueOf<MapContent>(EndMapReader().read(written(slotsOnly))) == slotsOnly);
}

TEST_CASE("EndMap slot rules: a slot's starting money and general_powers, written and read back") {
    const MapContent mapContent = startingMoneyContent();
    CHECK(mapContent.mapInfo.formatVersion == FormatVersionRule::startingMoneyAndGeneralPowersVersion);
    CHECK(mapContent.mapInfo.minimumEndVersion == "0.1.7");
    const std::string bytes = written(mapContent);
    CHECK(std::uint8_t(bytes.at(63)) == FormatVersionRule::startingMoneyAndGeneralPowersVersion);
    const MapContent readMapContent = valueOf<MapContent>(EndMapReader().read(bytes));
    CHECK(readMapContent == mapContent);
    CHECK(readMapContent.mapSlots.at(0).startingMoney == "10000");
    CHECK(readMapContent.mapSlots.at(1).startingMoney == "0");
    CHECK(readMapContent.mapSlots.at(2).startingMoney.empty());
    CHECK(written(mapContent) == bytes);
    // A version 3 map read by this build: every slot's starting money is the lobby's.
    const MapContent slotRulesMapContent = valueOf<MapContent>(EndMapReader().read(written(slotRulesContent())));
    CHECK(slotRulesMapContent == slotRulesContent());
    for (const auto& mapSlotRow: slotRulesMapContent.mapSlots) {
        CHECK(mapSlotRow.startingMoney.empty());
    }
    // A slot's starting money set back to the lobby's and the rule taken away: version 3 again.
    MapContent backToVersion3 = mapContent;
    for (auto& mapSlotRow: backToVersion3.mapSlots) {
        mapSlotRow.startingMoney.clear();
    }
    backToVersion3.mapRules.erase(backToVersion3.mapRules.begin());
    FormatVersionRule().applyTo(backToVersion3);
    CHECK(backToVersion3.mapInfo.formatVersion == FormatVersionRule::slotRulesVersion);
    CHECK(written(backToVersion3) == written(slotRulesContent()));
}

TEST_CASE("EndMap slot rules: the rule radar, written and read back") {
    const MapContent mapContent = radarContent();
    CHECK(mapContent.mapInfo.formatVersion == FormatVersionRule::radarVersion);
    CHECK(mapContent.mapInfo.minimumEndVersion == "0.1.7");
    const std::string bytes = written(mapContent);
    CHECK(std::uint8_t(bytes.at(63)) == FormatVersionRule::radarVersion);
    const MapContent readMapContent = valueOf<MapContent>(EndMapReader().read(bytes));
    CHECK(readMapContent == mapContent);
    CHECK(RadarRule().isOn(readMapContent.mapRules));
    CHECK(written(mapContent) == bytes);
    // The rule taken away: version 4 again, byte for byte.
    MapContent backToVersion4 = mapContent;
    backToVersion4.mapRules.erase(backToVersion4.mapRules.begin() + 1);
    FormatVersionRule().applyTo(backToVersion4);
    CHECK(backToVersion4.mapInfo.formatVersion == FormatVersionRule::startingMoneyAndGeneralPowersVersion);
    CHECK(written(backToVersion4) == written(startingMoneyContent()));
}

TEST_CASE("EndMap slot rules: refused content is not written") {
    MapContent mapContent = slotRulesContent();
    mapContent.mapSlots.at(1).controller = "robot";
    const auto result = EndMapWriter().write(mapContent);
    const auto* writeError = std::get_if<WriteError>(&result);
    REQUIRE(writeError != nullptr);
    CHECK(writeError->message.find("unknown controller") != std::string::npos);
    // A map that has rules but says an older version: refused, it would hide them from an older END.
    MapContent olderVersion = slotRulesContent();
    olderVersion.mapInfo.formatVersion = FormatVersionRule::mapAnimationsVersion;
    olderVersion.mapInfo.minimumEndVersion = "0.1.6";
    CHECK(std::holds_alternative<WriteError>(EndMapWriter().write(olderVersion)));
    // A slot's starting money in a map that says version 3: refused, an END that reads only version 3 would give
    // the lobby's money.
    MapContent startingMoneyAsVersion3 = startingMoneyContent();
    startingMoneyAsVersion3.mapInfo.formatVersion = FormatVersionRule::slotRulesVersion;
    CHECK(std::holds_alternative<WriteError>(EndMapWriter().write(startingMoneyAsVersion3)));
    // Starting money the checker refuses.
    MapContent badStartingMoney = startingMoneyContent();
    badStartingMoney.mapSlots.at(1).startingMoney = "-5";
    const auto badStartingMoneyResult = EndMapWriter().write(badStartingMoney);
    const auto* badStartingMoneyError = std::get_if<WriteError>(&badStartingMoneyResult);
    REQUIRE(badStartingMoneyError != nullptr);
    CHECK(badStartingMoneyError->message.find("starting_money") != std::string::npos);
}

TEST_CASE("EndMap slot rules: files with broken or misplaced slot rules are refused") {
    using namespace sqlite_orm;
    const end_editor_tests::TemporaryFolder temporaryFolder("end-map-slot-rules");
    const MapContent mapContent = slotRulesContent();

    // A value the checker refuses, put in the file by another program.
    const auto badController = writtenFile(temporaryFolder, "bad-controller.endmap", mapContent);
    {
        auto storage = makeSlotRulesWritingStorage(badController.string(), {}, on_open({}));
        storage.update_all(set(c(&MapSlotRow::controller) = "robot"), where(c(&MapSlotRow::position) == 0));
    }
    auto error = readError(readFile(badController));
    REQUIRE(error.has_value());
    CHECK(error->readErrorKind == ReadErrorKind::badValue);

    // A flag that is neither 0 nor 1.
    const auto badFlag = writtenFile(temporaryFolder, "bad-flag.endmap", mapContent);
    {
        auto storage = makeSlotRulesWritingStorage(badFlag.string(), {}, on_open({}));
        storage.update_all(set(c(&MapSlotRow::factionHidden) = 7), where(c(&MapSlotRow::position) == 0));
    }
    error = readError(readFile(badFlag));
    REQUIRE(error.has_value());
    CHECK(error->readErrorKind == ReadErrorKind::badValue);

    // A file of version 3 without the slot rules tables, and one of version 1 with them: not the format's.
    const auto missingTable = writtenFile(temporaryFolder, "missing-table.endmap", mapContent);
    {
        auto storage = makeSlotRulesWritingStorage(missingTable.string(), {}, on_open({}));
        storage.drop_table("map_rules");
    }
    error = readError(readFile(missingTable));
    REQUIRE(error.has_value());
    CHECK(error->readErrorKind == ReadErrorKind::schemaMismatch);
    const auto extraTables = writtenFile(temporaryFolder, "extra-tables.endmap", fullContent());
    {
        auto storage = make_storage(extraTables.string(), schemaTables(firstVersionMapInfoTable()), slotRulesTables());
        storage.sync_schema();
    }
    error = readError(readFile(extraTables));
    REQUIRE(error.has_value());
    CHECK(error->readErrorKind == ReadErrorKind::schemaMismatch);

    // Version 4: a starting money that is not text (a blob: a number would be stored as text in a text column), and a
    // file whose header says 4 with version 3's map_slots.
    const MapContent startingMoneyMapContent = startingMoneyContent();
    const auto badStartingMoneyType =
        writtenFile(temporaryFolder, "bad-starting-money.endmap", startingMoneyMapContent);
    {
        auto storage = makeStartingMoneyWritingStorage(badStartingMoneyType.string(), {}, on_open({}));
        storage.update_all(set(c(&MapSlotRow::startingMoney) = std::vector<char>{'5', '0'}),
                           where(c(&MapSlotRow::position) == 0));
    }
    error = readError(readFile(badStartingMoneyType));
    REQUIRE(error.has_value());
    CHECK(error->readErrorKind == ReadErrorKind::badValue);
    const auto withoutStartingMoneyColumn = writtenFile(temporaryFolder, "without-column.endmap", mapContent);
    {
        auto storage = makeSlotRulesWritingStorage(withoutStartingMoneyColumn.string(), {}, on_open({}));
        storage.update_all(
            set(c(&MapInfoRow::formatVersion) = FormatVersionRule::startingMoneyAndGeneralPowersVersion));
        storage.pragma.user_version(int(FormatVersionRule::startingMoneyAndGeneralPowersVersion));
    }
    error = readError(readFile(withoutStartingMoneyColumn));
    REQUIRE(error.has_value());
    CHECK(error->readErrorKind == ReadErrorKind::schemaMismatch);
}

TEST_CASE("EndMap slot rules: part of the map's identity") {
    const ContentDigester contentDigester;
    const MapContent mapContent = slotRulesContent();
    const ContentDigest contentDigest = contentDigester.digest(mapContent);
    CHECK(contentDigester.digest(valueOf<MapContent>(EndMapReader().read(written(mapContent)))) == contentDigest);
    // A map with a rule is another map than the one without.
    MapContent withoutRules = mapContent;
    withoutRules.mapSlots.clear();
    withoutRules.mapRules.clear();
    FormatVersionRule().applyTo(withoutRules);
    CHECK(contentDigester.digest(withoutRules) != contentDigest);
    // Every column is in it.
    const auto changed = [&](const auto& change) {
        MapContent other = mapContent;
        change(other);
        return contentDigester.digest(other) != contentDigest;
    };
    CHECK(changed([](MapContent& other) {
        other.mapSlots.at(1).controller = std::string(SlotRuleValues::computerController);
    }));
    CHECK(changed([](MapContent& other) {
        other.mapSlots.at(1).controllerLocked = false;
    }));
    CHECK(changed([](MapContent& other) {
        other.mapSlots.at(1).factions = "FactionAmerica";
    }));
    CHECK(changed([](MapContent& other) {
        other.mapSlots.at(0).factionHidden = false;
    }));
    CHECK(changed([](MapContent& other) {
        other.mapSlots.at(1).difficulty = std::string(SlotRuleValues::hardDifficulty);
    }));
    CHECK(changed([](MapContent& other) {
        other.mapSlots.at(1).difficultyLocked = true;
    }));
    CHECK(changed([](MapContent& other) {
        other.mapSlots.at(1).startPositions = "1";
    }));
    CHECK(changed([](MapContent& other) {
        other.mapSlots.at(1).teams = "1;2";
    }));
    CHECK(changed([](MapContent& other) {
        other.mapSlots.at(1).startingObjects = std::string(SlotRuleValues::factionStartingObjects);
    }));
    CHECK(changed([](MapContent& other) {
        other.mapRules.at(0).value = std::string(MapRuleNames::engineVictory);
    }));

    // Version 4: the slots' starting money and the rule general_powers are in it too.
    const MapContent startingMoneyMapContent = startingMoneyContent();
    const ContentDigest startingMoneyDigest = contentDigester.digest(startingMoneyMapContent);
    CHECK(contentDigester.digest(valueOf<MapContent>(EndMapReader().read(written(startingMoneyMapContent)))) ==
          startingMoneyDigest);
    const auto startingMoneyChanged = [&](const auto& change) {
        MapContent other = startingMoneyMapContent;
        change(other);
        return contentDigester.digest(other) != startingMoneyDigest;
    };
    CHECK(startingMoneyChanged([](MapContent& other) {
        other.mapSlots.at(0).startingMoney = "10001";
    }));
    CHECK(startingMoneyChanged([](MapContent& other) {
        other.mapSlots.at(2).startingMoney = "0";
    }));
    CHECK(startingMoneyChanged([](MapContent& other) {
        other.mapRules.at(0).value = std::string(MapRuleNames::generalPowersOn);
    }));
}

// The file bytes and the identity of maps without slot rules, as END wrote them before map_slots and map_rules
// (taken with the code of before): unchanged, so their files, cache keys and lobby identities stay.
TEST_CASE("EndMap slot rules: a map without them is byte for byte what it was") {
    const ContentDigester contentDigester;
    const MapContent firstVersionMapContent = fullContent();
    const std::string firstVersionBytes = written(firstVersionMapContent);
    CHECK(std::uint8_t(firstVersionBytes.at(63)) == Format::firstVersion);
    CHECK(sha256Hex(firstVersionBytes) == "0cbfca0286f3fb62a94fe789d8f4ce2d5ed08f30fad9276571833d2a19c5e1b4");
    CHECK(contentDigester.digest(firstVersionMapContent).sha256Hex() ==
          "4a318c74399af80c6c8cdf7b9cf735195adc3760e948289e0200d1a0ebceb73f");

    MapContent secondVersionMapContent = fullContent();
    secondVersionMapContent.mapIni.at(1).text = bytesOf("Object A\n  ExtendModule ModuleTag_01\n  End\nEnd\n");
    FormatVersionRule().applyTo(secondVersionMapContent);
    const std::string secondVersionBytes = written(secondVersionMapContent);
    CHECK(std::uint8_t(secondVersionBytes.at(63)) == FormatVersionRule::mapAnimationsVersion);
    CHECK(sha256Hex(secondVersionBytes) == "36e80d0bca1b30519ba677744ff994184301d93b7a6e2c38ade2f5c53c0fb2f7");
    CHECK(contentDigester.digest(secondVersionMapContent).sha256Hex() ==
          "8158682b532d482fa1518a1a3586b49c2bbd3dda38931f45e0b4de4e0857ddd7");
}

// A version 3 map (slot rules without starting money, no rule general_powers) as END wrote it before format version
// 4 (taken with the code of before): the same file and identity, so the maps made with 0.1.7's slot rules stay.
TEST_CASE("EndMap slot rules: a version 3 map is byte for byte what it was") {
    const ContentDigester contentDigester;
    const MapContent mapContent = slotRulesContent();
    const std::string bytes = written(mapContent);
    CHECK(std::uint8_t(bytes.at(63)) == FormatVersionRule::slotRulesVersion);
    CHECK(sha256Hex(bytes) == "a1279a3d71040b14ce96273b0072d92f83244589ff9be9c1e4213390d1465ca0");
    CHECK(contentDigester.digest(mapContent).sha256Hex() ==
          "5e1c1c5105964f999f6584a09a2c5c38ad972bbd52364e3b04c998f1765c072d");
}
