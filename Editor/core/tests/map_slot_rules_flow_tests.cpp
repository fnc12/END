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

// A map's slot rules through the C ABI as a client sends them, read back from the store like a client
// (map_slot_rules, map_rules, map_slot_rules_check): one undo step per edit, a rule the map cannot
// play kept while it is being made but refused by Save with the checker's words, saved into the .endmap
// (map_slots, map_rules, format version 3; version 4 with a slot's starting money and the general's powers off) and
// opened again with them, the agent server's reader.
#include "agent/readers/store_map_reader.h"
#include "end_editor/editor_core_c.h"
#include "storage.h"
#include "temporary_folder.h"
#include "test_big_writer.h"
#include "test_commands.h"
#include "test_map_writer.h"

#include "end_map/format_version_rule.h"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string>
#include <vector>

using namespace end_editor;
using namespace end_editor_tests;

namespace {
    // The test map with `startPositions` start waypoints in a made-up game, opened.
    class SlotRulesFlow {
      public:
        SlotRulesFlow(const std::string& name, int startPositions) :
            gameTemporaryFolder(name), savedTemporaryFolder(name + "-saved") {
            this->folder = this->gameTemporaryFolder.path();
            this->saved = this->savedTemporaryFolder.path();
            writeBig(this->folder / "MapsZH.big", {{"Maps\\Test Map\\Test Map.map", refPack(testMap(startPositions))}});
            writeBig(this->folder / "INIZH.big",
                     {{"Data\\INI\\Object\\Test.ini", "Object TestTank\n  Side = America\n  KindOf = VEHICLE\nEnd\n"},
                      {"Data\\INI\\Default\\Object.ini",
                       "Object DefaultThingTemplate\n  BuildCost = 0\n  BuildTime = 1\n  Scale = 1.0\nEnd\n"}});
            this->dbPath = (this->folder / "store.sqlite").string();
            REQUIRE(end_editor_initialize(this->dbPath.c_str()));
            this->reader.emplace(makeStorage(this->dbPath));
            this->send("game.open\t" + argument(this->folder));
            this->open("maps/test map/test map.map");
        }

        ~SlotRulesFlow() {
            end_editor_shutdown();
        }

        void open(const std::string& path) {
            this->send("map.open\t" + argument(path));
            REQUIRE(this->reader->get<MapRow>(1).state == "ready");
        }

        void send(const std::string& command) {
            const std::string result = end_editor_send(command.c_str());
            INFO(command);
            REQUIRE(result.empty());
            this->run();
            INFO(this->reader->get<MapEditorRow>(1).note);
            REQUIRE(this->reader->get<MapEditorRow>(1).noteKind != "error");
        }

        // A command refused when it is read: its code; when it runs: its note.
        std::string refused(const std::string& command) {
            const std::string result = end_editor_send(command.c_str());
            this->run();
            if (!result.empty()) {
                return result;
            }
            const auto editor = this->reader->get<MapEditorRow>(1);
            if (editor.noteKind != "error") {
                return "";
            }
            return editor.note;
        }

        void run() {
            while (end_editor_pending_work() > 0) {
                end_editor_update();
            }
        }

        std::vector<end_map::MapSlotRow> slots() {
            return this->reader->get_all<end_map::MapSlotRow>(sqlite_orm::order_by(&end_map::MapSlotRow::position));
        }

        std::vector<end_map::MapRuleRow> rules() {
            return this->reader->get_all<end_map::MapRuleRow>(sqlite_orm::order_by(&end_map::MapRuleRow::key));
        }

        std::string problem() {
            return this->reader->get<MapSlotRulesCheckRow>(1).problem;
        }

        // With the slot commands: a locked human in slot 0 with a hidden faction, no start position and team 1 or 2;
        // slots 1 and 2 locked computers the map's triggers drive, at start 1 or 2, team 1 and team 2; no starting
        // objects; victory by the triggers. One edit per command, on a map without slot rules.
        void sendHumanAndTwoMapComputers() {
            const std::vector<std::string> commands{
                "map.slots.add",
                "map.slots.add",
                "map.slots.add",
                "map.slots.set\t0\tcontroller\thuman",
                "map.slots.set\t0\tcontroller_locked\t1",
                "map.slots.set\t0\tfactions\tFactionAmerica",
                "map.slots.set\t0\tfaction_hidden\t1",
                "map.slots.set\t0\tstart_positions\tnone",
                "map.slots.set\t0\tteams\t1;2",
                "map.slots.set\t0\tstarting_objects\tnone",
            };
            for (const auto& command: commands) {
                this->send(command);
            }
            for (const std::string position: {"1", "2"}) {
                this->send("map.slots.set\t" + position + "\tcontroller\tmap");
                this->send("map.slots.set\t" + position + "\tcontroller_locked\t1");
                this->send("map.slots.set\t" + position + "\tfactions\tFactionAmerica;FactionChina;FactionGLA");
                this->send("map.slots.set\t" + position + "\tdifficulty\tmedium");
                this->send("map.slots.set\t" + position + "\tstart_positions\t1;2");
                this->send("map.slots.set\t" + position + "\tteams\t" + position);
                this->send("map.slots.set\t" + position + "\tstarting_objects\tnone");
            }
            this->send("map.rules.set\tvictory\ttriggers");
        }

        TemporaryFolder gameTemporaryFolder;
        TemporaryFolder savedTemporaryFolder;
        std::filesystem::path folder;
        std::filesystem::path saved;
        std::string dbPath;
        std::optional<Storage> reader;
    };
}

TEST_CASE("Map slot rules: made with the slot commands, one undo step per edit, refused by Save while the map cannot "
          "play them") {
    SlotRulesFlow flow("end-editor-slot-rules", 2);
    CHECK(flow.slots().empty());
    CHECK(flow.rules().empty());
    CHECK(flow.problem().empty());

    const auto revision = flow.reader->get<MapRow>(1).propertiesRevision;
    flow.sendHumanAndTwoMapComputers();
    CHECK(flow.reader->get<MapRow>(1).propertiesRevision > revision);
    const auto madeSlots = flow.slots();
    REQUIRE(madeSlots.size() == 3);
    CHECK(madeSlots.at(0).controller == "human");
    CHECK(madeSlots.at(0).startPositions == "none");
    CHECK(madeSlots.at(1).controller == "map");
    CHECK(madeSlots.at(2).teams == "2");
    CHECK(flow.rules() == std::vector<end_map::MapRuleRow>{{"victory", "triggers"}});
    CHECK(flow.problem().empty());
    CHECK(flow.reader->get<MapRow>(1).edited);

    // An edit the checker refuses is kept (the next one may make it right); Save refuses the map, in the
    // checker's words.
    flow.send("map.slots.set\t0\tcontroller\tmap");
    CHECK(flow.slots().at(0).controller == "map");
    CHECK(flow.problem() == "map_slots: no slot a human may take");
    const auto refusedSave = flow.saved / "refused.endmap";
    CHECK(flow.refused("map.save\t" + argument(refusedSave)) ==
          "error: not saved, the slot rules cannot be played: map_slots: no slot a human may take");
    CHECK_FALSE(std::filesystem::exists(refusedSave));

    // Refused when it runs: a slot the map does not have.
    CHECK(flow.refused("map.slots.delete\t5") == "error: the map has no slot 5");
    // Refused when it is read.
    CHECK(flow.refused("map.slots.set\t0\tcontroller\trobot") == "error:bad_argument");

    // One undo step each: back to the rules as made, then to before the victory rule, and forward again.
    flow.send("map.undo");
    CHECK(flow.slots() == madeSlots);
    CHECK(flow.problem().empty());
    flow.send("map.undo");
    CHECK(flow.slots() == madeSlots);
    CHECK(flow.rules().empty());
    flow.send("map.redo");
    CHECK(flow.slots() == madeSlots);
    CHECK(flow.rules() == std::vector<end_map::MapRuleRow>{{"victory", "triggers"}});

    // The map's start positions: two slots that take one need two.
    flow.send("map.slots.add");
    flow.send("map.slots.set\t3\tcontroller\tcomputer");
    CHECK(flow.problem() == "map_slots: 3 slots take a start position, the map has 2");
    flow.send("map.slots.delete\t3");
    CHECK(flow.problem().empty());
}

TEST_CASE("Map slot rules: saved into the .endmap, opened again and saved again with them, cleared") {
    SlotRulesFlow flow("end-editor-slot-rules-save", 2);
    flow.sendHumanAndTwoMapComputers();
    flow.send("map.slots.set\t1\tdifficulty\thard");
    const auto madeSlots = flow.slots();
    const auto withRules = flow.saved / "with-rules.endmap";
    flow.send("map.save\t" + argument(withRules));

    auto content = endMapContent(withRules);
    CHECK(content.mapSlots == madeSlots);
    CHECK(content.mapRules == std::vector<end_map::MapRuleRow>{{"victory", "triggers"}});
    CHECK(content.mapInfo.formatVersion == end_map::FormatVersionRule::slotRulesVersion);

    // Opened again: the same rules, nothing edited; saved again (to another file) it keeps them.
    flow.open(withRules.string());
    CHECK(flow.slots() == madeSlots);
    CHECK(flow.rules() == std::vector<end_map::MapRuleRow>{{"victory", "triggers"}});
    CHECK_FALSE(flow.reader->get<MapRow>(1).edited);
    const auto savedAgain = flow.saved / "saved-again.endmap";
    flow.send("map.save\t" + argument(savedAgain));
    content = endMapContent(savedAgain);
    CHECK(content.mapSlots == madeSlots);
    CHECK(content.mapRules == std::vector<end_map::MapRuleRow>{{"victory", "triggers"}});

    // The agent server's reader.
    agent::StoreMapReader storeMapReader(*flow.reader);
    const auto mapSlotRules = storeMapReader.mapSlotRules();
    REQUIRE(mapSlotRules);
    REQUIRE(mapSlotRules->slots.size() == 3);
    CHECK(mapSlotRules->slots.at(1) == agent::MapSlot{1,
                                                      "map",
                                                      true,
                                                      "FactionAmerica;FactionChina;FactionGLA",
                                                      false,
                                                      "hard",
                                                      false,
                                                      "1;2",
                                                      "1",
                                                      "none",
                                                      ""});
    CHECK(mapSlotRules->rules == std::vector<agent::MapRule>{{"victory", "triggers"}});
    CHECK(mapSlotRules->problem.empty());

    // Cleared: the map is saved without them, in the format version of before.
    flow.send("map.slots.clear");
    CHECK(flow.slots().empty());
    CHECK(flow.rules().empty());
    const auto cleared = flow.saved / "cleared.endmap";
    flow.send("map.save\t" + argument(cleared));
    content = endMapContent(cleared);
    CHECK(content.mapSlots.empty());
    CHECK(content.mapRules.empty());
    CHECK(content.mapInfo.formatVersion < end_map::FormatVersionRule::slotRulesVersion);
}

TEST_CASE("Map slot rules: more slots that take a start position than the map has, refused by Save") {
    SlotRulesFlow flow("end-editor-slot-rules-one-start", 1);
    flow.sendHumanAndTwoMapComputers();
    CHECK(flow.problem() == "map_slots: 2 slots take a start position, the map has 1");
    const auto refusedSave = flow.saved / "refused.endmap";
    CHECK(flow.refused("map.save\t" + argument(refusedSave)) ==
          "error: not saved, the slot rules cannot be played: map_slots: 2 slots take a start position, the map has 1");
    CHECK_FALSE(std::filesystem::exists(refusedSave));
}

TEST_CASE("Map slot rules: a slot's starting money and the general's powers off, saved as format version 4, opened "
          "again, undone") {
    SlotRulesFlow flow("end-editor-slot-rules-money", 2);
    flow.sendHumanAndTwoMapComputers();
    const auto revision = flow.reader->get<MapRow>(1).propertiesRevision;
    flow.send("map.slots.set\t0\tstarting_money\t0");
    flow.send("map.slots.set\t1\tstarting_money\t10000");
    flow.send("map.rules.set\tgeneral_powers\toff");
    CHECK(flow.reader->get<MapRow>(1).propertiesRevision > revision);
    CHECK(flow.slots().at(0).startingMoney == "0");
    CHECK(flow.slots().at(1).startingMoney == "10000");
    CHECK(flow.slots().at(2).startingMoney.empty());
    CHECK(flow.rules() == std::vector<end_map::MapRuleRow>{{"general_powers", "off"}, {"victory", "triggers"}});
    CHECK(flow.problem().empty());

    // Starting money that is not a number: kept, Save refuses it in the checker's words; undone.
    flow.send("map.slots.set\t2\tstarting_money\tlots");
    CHECK(flow.problem() == "map_slots: slot 2: starting_money: 'lots' is not a number from 0 to 2147483647");
    const auto refusedSave = flow.saved / "refused.endmap";
    CHECK(flow.refused("map.save\t" + argument(refusedSave)) ==
          "error: not saved, the slot rules cannot be played: map_slots: slot 2: starting_money: 'lots' is not a "
          "number from 0 to 2147483647");
    CHECK_FALSE(std::filesystem::exists(refusedSave));
    flow.send("map.undo");
    CHECK(flow.slots().at(2).startingMoney.empty());
    CHECK(flow.problem().empty());
    // Refused when it is read: a rule value general_powers does not have.
    CHECK(flow.refused("map.rules.set\tgeneral_powers\tsome") == "error:bad_argument");

    const auto madeSlots = flow.slots();
    const auto withMoney = flow.saved / "with-money.endmap";
    flow.send("map.save\t" + argument(withMoney));
    auto content = endMapContent(withMoney);
    CHECK(content.mapInfo.formatVersion == end_map::FormatVersionRule::startingMoneyAndGeneralPowersVersion);
    CHECK(content.mapSlots == madeSlots);
    CHECK(content.mapRules == std::vector<end_map::MapRuleRow>{{"general_powers", "off"}, {"victory", "triggers"}});

    // Opened again: the same rules; the agent server's reader gives the starting money.
    flow.open(withMoney.string());
    CHECK(flow.slots() == madeSlots);
    CHECK(flow.rules() == std::vector<end_map::MapRuleRow>{{"general_powers", "off"}, {"victory", "triggers"}});
    agent::StoreMapReader storeMapReader(*flow.reader);
    const auto mapSlotRules = storeMapReader.mapSlotRules();
    REQUIRE(mapSlotRules);
    REQUIRE(mapSlotRules->slots.size() == 3);
    CHECK(mapSlotRules->slots.at(1).startingMoney == "10000");
    CHECK(mapSlotRules->rules == std::vector<agent::MapRule>{{"general_powers", "off"}, {"victory", "triggers"}});

    // The general's powers on again and every slot the lobby's money: the map is saved as version 3.
    flow.send("map.rules.set\tgeneral_powers\ton");
    flow.send("map.slots.set\t0\tstarting_money\t");
    flow.send("map.slots.set\t1\tstarting_money\t");
    CHECK(flow.rules() == std::vector<end_map::MapRuleRow>{{"victory", "triggers"}});
    const auto withoutMoney = flow.saved / "without-money.endmap";
    flow.send("map.save\t" + argument(withoutMoney));
    content = endMapContent(withoutMoney);
    CHECK(content.mapInfo.formatVersion == end_map::FormatVersionRule::slotRulesVersion);
}

TEST_CASE("Map slot rules: every player's radar on, saved as format version 5, opened again, normal again") {
    SlotRulesFlow flow("end-editor-slot-rules-radar", 2);
    flow.sendHumanAndTwoMapComputers();
    flow.send("map.rules.set\tradar\ton");
    CHECK(flow.rules() == std::vector<end_map::MapRuleRow>{{"radar", "on"}, {"victory", "triggers"}});
    CHECK(flow.problem().empty());
    // Refused when it is read: a value the rule does not have.
    CHECK(flow.refused("map.rules.set\tradar\toff") == "error:bad_argument");

    const auto withRadar = flow.saved / "with-radar.endmap";
    flow.send("map.save\t" + argument(withRadar));
    auto content = endMapContent(withRadar);
    CHECK(content.mapInfo.formatVersion == end_map::FormatVersionRule::radarVersion);
    CHECK(content.mapRules == std::vector<end_map::MapRuleRow>{{"radar", "on"}, {"victory", "triggers"}});

    // Opened again: the same rule, which the agent server's reader gives too.
    flow.open(withRadar.string());
    CHECK(flow.rules() == std::vector<end_map::MapRuleRow>{{"radar", "on"}, {"victory", "triggers"}});
    agent::StoreMapReader storeMapReader(*flow.reader);
    const auto mapSlotRules = storeMapReader.mapSlotRules();
    REQUIRE(mapSlotRules);
    CHECK(mapSlotRules->rules == std::vector<agent::MapRule>{{"radar", "on"}, {"victory", "triggers"}});

    // The radar normal again: no row, the map is saved as version 3.
    flow.send("map.rules.set\tradar\tnormal");
    CHECK(flow.rules() == std::vector<end_map::MapRuleRow>{{"victory", "triggers"}});
    const auto withoutRadar = flow.saved / "without-radar.endmap";
    flow.send("map.save\t" + argument(withoutRadar));
    content = endMapContent(withoutRadar);
    CHECK(content.mapInfo.formatVersion == end_map::FormatVersionRule::slotRulesVersion);
}
