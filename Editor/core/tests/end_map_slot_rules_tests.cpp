// The slot rules and map rules of an END map file (map_slots, map_rules): what SlotRulesChecker refuses, the format
// version they need (FormatVersionRule), the file round trip, the map's identity, and maps without them staying
// byte for byte what they were.
#include "end_map_fixtures.h"

#include "end_map/content_digester.h"
#include "end_map/end_map_reader.h"
#include "end_map/end_map_writer.h"
#include "end_map/format_version_rule.h"
#include "end_map/map_rule_names.h"
#include "end_map/sha256.h"
#include "end_map/slot_rule_values.h"
#include "end_map/slot_rules_checker.h"
#include "end_map/victory_rule.h"
#include "schema.h"
#include "temporary_folder.h"

#include <catch2/catch_test_macros.hpp>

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
    SECTION("without them, as before") {
        CHECK(formatVersionRule.requiredVersion(fullContent()) == Format::firstVersion);
    }
}

TEST_CASE("FormatVersionRule", "[minimumEndVersion]") {
    const FormatVersionRule formatVersionRule;
    CHECK(formatVersionRule.minimumEndVersion(FormatVersionRule::slotRulesVersion) == "0.1.7");
    CHECK(Format::version == FormatVersionRule::slotRulesVersion);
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
