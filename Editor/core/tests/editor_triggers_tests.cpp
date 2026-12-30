// The END triggers in the editor (END-TRIGGERS-DESIGN.md 12, phase 3): every triggers.* command
// through the C ABI as a client sends it, read back from the store like a client; refusals; one undo
// step per edit; saved, undone and saved again byte for byte; purple of the predefined initial values (and none
// of the map's own triggers, categories and variables: the game has no END triggers to differ from);
// the trigger tables of the .endmap; the agent server's requests; the last test play's runtime
// errors read from its play.log. The game data is made up here.
#include "agent/readers/store_trigger_reader.h"
#include "agent/request_parser.h"
#include "commands.h"
#include "end_editor/editor_core_c.h"
#include "storage.h"
#include "temporary_folder.h"
#include "test_commands.h"
#include "test_big_writer.h"
#include "test_map_writer.h"

#include "end_map/end_map_reader.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iterator>
#include <string_view>
#include <thread>

using namespace end_editor;
using namespace end_editor_tests;

namespace {
    std::string readFile(const std::filesystem::path& path) {
        std::ifstream file(path, std::ios::binary);
        return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    }

    constexpr std::string_view objectsIni = R"(Object TestDerrick
  Side = Civilian
  KindOf = STRUCTURE
  Behavior = AutoDepositUpdate ModuleTag_05
    DepositTiming = 3000
    DepositAmount = 200
    InitialCaptureBonus = 1000
  End
End
Object TestDerrickReskin
  Side = Civilian
  KindOf = STRUCTURE
  Behavior = AutoDepositUpdate ModuleTag_05
    DepositTiming = 3000
  End
End
Object TestTank
  Side = America
  KindOf = VEHICLE
End
)";

    // A game with an oil derrick (DepositAmount 200), the test map opened.
    class TriggerFlow {
      public:
        explicit TriggerFlow(const std::string& name) :
            gameTemporaryFolder(name), savedTemporaryFolder(name + "-saved") {
            this->folder = this->gameTemporaryFolder.path();
            this->saved = this->savedTemporaryFolder.path();  // never inside the game folder
            writeBig(this->folder / "MapsZH.big", {{"Maps\\Test Map\\Test Map.map", refPack(testMap())}});
            writeBig(
                this->folder / "INIZH.big",
                {{"Data\\INI\\Object\\Test.ini", std::string(objectsIni)},
                 // Three playable factions (America, its Laser General, China) and the civilians: the sides of side(...).
                 {"Data\\INI\\PlayerTemplate.ini",
                  "PlayerTemplate FactionCivilian\n  Side = Civilian\n  PlayableSide = No\nEnd\n"
                  "PlayerTemplate FactionAmerica\n  Side = America\n  BaseSide = USA\n  PlayableSide = Yes\nEnd\n"
                  "PlayerTemplate FactionAmericaLaserGeneral\n  Side = AmericaLaserGeneral\n  BaseSide = USA\n"
                  "  PlayableSide = Yes\nEnd\n"
                  "PlayerTemplate FactionChina\n  Side = China\n  PlayableSide = Yes\nEnd\n"},
                 {"Data\\INI\\Default\\Object.ini",
                  "Object DefaultThingTemplate\n  BuildCost = 0\n  BuildTime = 1\n  Scale = 1.0\nEnd\n"}});
            this->dbPath = (this->folder / "store.sqlite").string();
            REQUIRE(end_editor_initialize(this->dbPath.c_str()));
            this->reader.emplace(makeStorage(this->dbPath));
            this->send("game.open\t" + argument(this->folder));
            this->open("maps/test map/test map.map");
        }

        ~TriggerFlow() {
            end_editor_shutdown();
        }

        void open(const std::string& path) {
            this->send("map.open\t" + argument(path));
            INFO(this->reader->get<MapRow>(1).message);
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
            const auto editor = this->reader->get<MapEditorRow>(1);
            if (!result.empty()) {
                return result + " " + editor.note;
            }
            if (editor.noteKind != "error") {
                return "";
            }
            const std::string_view prefix = "error: ";
            if (editor.note.substr(0, prefix.size()) == prefix) {
                return editor.note.substr(prefix.size());
            }
            return editor.note;
        }

        void run() {
            while (end_editor_pending_work() > 0) {
                end_editor_update();
            }
        }

        MapRow map() {
            return this->reader->get<MapRow>(1);
        }

        MapTriggerRow trigger(const std::string& name) {
            using namespace sqlite_orm;
            auto rows = this->reader->get_all<MapTriggerRow>(where(c(&MapTriggerRow::name) == name));
            REQUIRE(rows.size() == 1);
            return rows.front();
        }

        std::vector<MapTriggerLineRow> lines(const std::string& name) {
            using namespace sqlite_orm;
            const auto id = this->trigger(name).id;
            return this->reader->get_all<MapTriggerLineRow>(where(c(&MapTriggerLineRow::triggerId) == id),
                                                            order_by(&MapTriggerLineRow::position));
        }

        MapTriggerLineRow line(const std::string& name, const std::string& path) {
            for (auto& row: this->lines(name)) {
                if (row.path == path && row.kind != "section" && row.kind != "then" && row.kind != "else") {
                    return row;
                }
            }
            FAIL("no line " + path);
            return {};
        }

        std::vector<MapTriggerPartRow> parts(std::int64_t lineId) {
            using namespace sqlite_orm;
            return this->reader->get_all<MapTriggerPartRow>(where(c(&MapTriggerPartRow::lineId) == lineId),
                                                            order_by(&MapTriggerPartRow::position));
        }

        std::optional<MapPredefinedVariableRow> predefined(const std::string& reference) {
            using namespace sqlite_orm;
            auto rows = this->reader->get_all<MapPredefinedVariableRow>(
                where(c(&MapPredefinedVariableRow::reference) == reference));
            if (rows.empty()) {
                return std::nullopt;
            }
            return rows.front();
        }

        TemporaryFolder gameTemporaryFolder;
        TemporaryFolder savedTemporaryFolder;
        std::filesystem::path folder;
        std::filesystem::path saved;
        std::string dbPath;
        std::optional<Storage> reader;
    };

    // The Hormuz-like set the flow builds, step by step; each step one undo step.
    const std::vector<std::string> buildSteps{
        "triggers.category.add\tOil",
        "triggers.variable.add\tTensionPoints\tinteger\t0",
        "triggers.variable.add\tTensionLevel\tinteger\t0",
        "triggers.add\tOil\tOil income",
        "triggers.line.add\tOil income\tevents/0\ttime.every(5)",
        "triggers.line.add\tOil income\tactions/0\tset TensionLevel = TensionPoints / 100",
        "triggers.line.add\tOil income\tactions/1\tset DepositAmount[object_type(\"TestDerrick\")] = 100",
        "triggers.arg.set\tOil income\tactions/1/value\t100 + 20 * TensionLevel",
        "triggers.line.add\tOil income\tactions/2\tif TensionLevel >= 8",
        "triggers.line.add\tOil income\tactions/2/then/0\toil.set_income(object_type(\"\"), 500)",
        "triggers.add\tOil\tStrait fighting",
        "triggers.line.add\tStrait fighting\tevents/0\tobject.did_die()",
        "triggers.line.add\tStrait fighting\tconditions/0\tarea.contains(area(\"Water Area 1\"), event.object())",
        "triggers.line.add\tStrait fighting\tactions/0\tset TensionPoints = min(1000, TensionPoints + 10)",
        "triggers.comment\tStrait fighting\tAn object dies in the strait:\\ntension rises.",
    };
}

TEST_CASE("Triggers: the commands are read once, malformed ones refused before they run") {
    using commands::parse;
    const auto error = [](std::string_view text) {
        auto parsed = parse(text);
        REQUIRE(std::holds_alternative<commands::Error>(parsed));
        return std::get<commands::Error>(parsed);
    };
    CHECK(error("triggers.add\tOil").code == "error:missing_argument");
    CHECK(error("triggers.line.add\tT\tactions/x\tobject.did_die()").code == "error:bad_argument");
    CHECK(error("triggers.line.add\tT\tevents/0/then/0\tobject.did_die()").code == "error:bad_argument");
    CHECK(error("triggers.flags\tT\tyes\t1").code == "error:bad_argument");
    CHECK(error("triggers.variable.add\tX\tfloat\t0").code == "error:bad_argument");
    CHECK(error("triggers.frobnicate").code == "error:unknown_command");
    // An expression that does not parse: refused with where it is.
    const auto badArgument = error("triggers.arg.set\tT\tactions/0/argument/0\tmin(1,");
    CHECK(badArgument.code == "error:bad_argument");
    REQUIRE(badArgument.sourceSpan);
    CHECK(badArgument.sourceSpan->line == 1);
    const auto badLine = error("triggers.line.add\tT\tactions/0\tset = 1");
    REQUIRE(badLine.sourceSpan);
    CHECK(badLine.sourceSpan->line == 1);
    CHECK(badLine.sourceSpan->column == 5);
    // One line only.
    CHECK(error("triggers.line.add\tT\tactions/0\tset A = 1; set B = 2").code == "error:bad_argument");
    // A trigger's text is one argument: its line breaks are written \n (the command is one line).
    const auto badText = error("triggers.set_text\tT\ttrigger \"T\" {\\n  events {\\n    nope(\\n  }\\n}\\n");
    REQUIRE(badText.sourceSpan);
    CHECK(badText.sourceSpan->line == 3);

    auto added = parse("triggers.line.add\tT\tactions/2/then/0\tif X > 1");
    REQUIRE(std::holds_alternative<commands::Command>(added));
    auto& edit = std::get<TriggerEdit>(std::get<commands::Command>(added));
    auto& addTriggerLine = std::get<AddTriggerLine>(edit);
    CHECK(addTriggerLine.linePath.describe() == "actions/2/then/0");
    CHECK(std::holds_alternative<etg::Action>(addTriggerLine.triggerLine.node));
    // A whole trigger in one command: line breaks and tabs escaped; the last argument is also the
    // rest of the line, so a tab written as it is stays in the text.
    for (const auto* command:
         {"triggers.set_text\tT\ttrigger \"T\" {\\n  events {\\n  }\\n  actions {\\n\\t// a\\ttab\\n  }\\n}\\n",
          "triggers.set_text\tT\ttrigger \"T\" {\\n  events {\\n  }\\n  actions {\\n\t// a\ttab\\n  }\\n}\\n"}) {
        auto text = parse(command);
        REQUIRE(std::holds_alternative<commands::Command>(text));
        auto& setTriggerText = std::get<SetTriggerText>(std::get<TriggerEdit>(std::get<commands::Command>(text)));
        CHECK(setTriggerText.name == "T");
    }
    // The same text with its line breaks as they are is refused: a command is one line.
    const auto rawLines = error("triggers.set_text\tT\ttrigger \"T\" {\n  events {\n  }\n}\n");
    CHECK(rawLines.code == "error:bad_argument");
    CHECK(rawLines.note.find("\\n") != std::string::npos);
}

TEST_CASE("Triggers: a whole set built with the commands, one undo step each, the store as the clients read it") {
    TriggerFlow flow("end-editor-triggers-flow");
    const auto empty = flow.map().undoCount;
    for (std::size_t step = 0; step < buildSteps.size(); ++step) {
        flow.send(buildSteps.at(step));
        CHECK(flow.map().undoCount == int(empty + step + 1));
    }
    CHECK(flow.map().edited);
    CHECK(flow.map().triggerErrors == 0);

    // The tree: the category and its triggers. Never purple: the game has no END triggers to compare
    // them with, so they differ from nothing (purple is for what differs from the game's original).
    const auto categories = flow.reader->get_all<MapTriggerCategoryRow>();
    REQUIRE(categories.size() == 1);
    CHECK(categories.front().name == "Oil");
    CHECK(categories.front().triggerCount == 2);
    CHECK_FALSE(categories.front().purple);
    const auto income = flow.trigger("Oil income");
    CHECK_FALSE(income.purple);
    // The map's variables: not purple either.
    CHECK(flow.reader->count<MapTriggerVariableRow>() == 2);
    for (const auto& mapTriggerVariableRow: flow.reader->iterate<MapTriggerVariableRow>()) {
        CHECK_FALSE(mapTriggerVariableRow.purple);
    }
    CHECK(income.eventCount == 1);
    CHECK(income.actionCount == 3);
    CHECK(income.text == "trigger \"Oil income\" category \"Oil\" {\n"
                         "  events {\n"
                         "    time.every(5)\n"
                         "  }\n"
                         "  actions {\n"
                         "    set TensionLevel = TensionPoints / 100\n"
                         "    set DepositAmount[object_type(\"TestDerrick\")] = 100 + 20 * TensionLevel\n"
                         "    if TensionLevel >= 8 {\n"
                         "      oil.set_income(object_type(\"\"), 500)\n"
                         "    }\n"
                         "  }\n"
                         "}\n");
    CHECK(flow.trigger("Strait fighting").comment == "An object dies in the strait:\ntension rises.");

    // The lines: headers, lines with their paths, the if's blocks.
    std::vector<std::string> kinds;
    for (const auto& row: flow.lines("Oil income")) {
        kinds.push_back(row.kind + " " + row.path);
    }
    CHECK(kinds == std::vector<std::string>{"section events/0",
                                            "event events/0",
                                            "section conditions/0",
                                            "section actions/0",
                                            "set actions/0",
                                            "set actions/1",
                                            "if actions/2",
                                            "then actions/2/then/0",
                                            "action actions/2/then/0",
                                            "else actions/2/else/0"});
    const auto lines = flow.lines("Oil income");
    CHECK(lines.at(0).addPath == "events/1");
    CHECK(lines.at(4).dropPath == "actions/1");
    CHECK(lines.at(9).addPath == "actions/2/else/0");
    CHECK(flow.line("Oil income", "events/0").phrase == "Every 5 seconds of game time");

    // A nested argument: every part has its path, its type and its text.
    const auto deposit = flow.line("Oil income", "actions/1");
    CHECK(deposit.phrase == "Set Deposit amount of Object type \"TestDerrick\" to 100 + (20 × TensionLevel)");
    std::vector<std::string> parts;
    for (const auto& part: flow.parts(deposit.id)) {
        parts.push_back(part.text + "|" + part.path + "|" + part.valueType + "|" + part.textForm);
    }
    CHECK(parts == std::vector<std::string>{
                       "Set |||",
                       "Deposit amount of |actions/1/variable|integer|DepositAmount[object_type(\"TestDerrick\")]",
                       "Object type |actions/1/variable/key/0|object_type|object_type(\"TestDerrick\")",
                       "\"TestDerrick\"|actions/1/variable/key/0/argument/0|text|\"TestDerrick\"",
                       " to |||",
                       "100|actions/1/value/left|integer|100",
                       " + (|actions/1/value|integer|100 + 20 * TensionLevel",
                       "20|actions/1/value/right/left|integer|20",
                       " × |actions/1/value/right|integer|20 * TensionLevel",
                       "TensionLevel|actions/1/value/right/right|integer|TensionLevel",
                       ")|actions/1/value|integer|100 + 20 * TensionLevel",
                   });
    CHECK(flow.parts(deposit.id).at(1).slot == "variable");
    // Set a nested argument deeper: the 20 becomes a call with its own arguments.
    flow.send("triggers.arg.set\tOil income\tactions/1/value/right/left\tmax(20, TensionPoints)");
    CHECK(flow.line("Oil income", "actions/1").text ==
          "set DepositAmount[object_type(\"TestDerrick\")] = 100 + max(20, TensionPoints) * TensionLevel");

    // A drag: the first action into the if's then block (to = before the move), then back.
    flow.send("triggers.line.move\tOil income\tactions/0\tactions/2/then/1");
    CHECK(flow.line("Oil income", "actions/1/then/1").text == "set TensionLevel = TensionPoints / 100");
    flow.send("triggers.line.move\tOil income\tactions/1/then/1\tactions/0");
    CHECK(flow.line("Oil income", "actions/0").text == "set TensionLevel = TensionPoints / 100");
    // Refused: into itself, into another kind of section, nowhere.
    CHECK(flow.refused("triggers.line.move\tOil income\tactions/2\tactions/2/then/0") ==
          "A line cannot go into itself");
    CHECK(flow.refused("triggers.line.move\tOil income\tactions/0\tevents/0") == "Only events go into Events");
    CHECK(flow.refused("triggers.line.move\tOil income\tactions/7\tactions/0") == "No line actions/7 in this trigger");
    CHECK(flow.refused("triggers.line.add\tOil income\tevents/0\tset TensionLevel = 1").substr(0, 15) ==
          "error:bad_argum");
    CHECK(flow.refused("triggers.arg.set\tOil income\tactions/0/argument/3\t1") ==
          "No argument actions/0/argument/3 in this trigger");

    // A line turned off is a comment, shown grey; on again it is the line.
    flow.send("triggers.line.enable\tOil income\tevents/0\t0");
    const auto off = flow.line("Oil income", "events/0");
    CHECK(off.kind == "event");
    CHECK_FALSE(off.enabled);
    CHECK(off.text == "// time.every(5)");
    CHECK(flow.refused("triggers.line.enable\tOil income\tactions/2\t0") ==
          "An if block cannot be turned off as one line; turn off its lines");
    flow.send("triggers.line.enable\tOil income\tevents/0\t1");
    CHECK(flow.line("Oil income", "events/0").enabled);

    // Flags, rename (trigger("...") follows), variables renamed in their uses.
    flow.send("triggers.line.add\tStrait fighting\tactions/1\ttrigger.enable(trigger(\"Oil income\"), false)");
    flow.send("triggers.flags\tOil income\t1\t0");
    CHECK_FALSE(flow.trigger("Oil income").initiallyOn);
    flow.send("triggers.rename\tOil income\tIncome");
    CHECK(flow.line("Strait fighting", "actions/1").text == "trigger.enable(trigger(\"Income\"), false)");
    flow.send("triggers.variable.set\tTensionPoints\tTension\tinteger\t5");
    CHECK(flow.line("Strait fighting", "actions/0").text == "set Tension = min(1000, Tension + 10)");
    CHECK(flow.refused("triggers.variable.add\tTension\tinteger\t0") == "There is a variable Tension already");
    CHECK(flow.refused("triggers.variable.add\t9lives\tinteger\t0").substr(0, 20) == "A variable name is a");
    CHECK(flow.refused("triggers.add\tNowhere\tX") == "No category \"Nowhere\"");
    CHECK(flow.refused("triggers.add\tOil\tIncome") == "There is a trigger \"Income\" already");
    CHECK(flow.refused("triggers.category.delete\tOil") ==
          "The category \"Oil\" has triggers: 2; move or delete them first");

    // Move a trigger out of its category and back, rename the category.
    flow.send("triggers.move\tIncome\t\t0");
    CHECK(flow.trigger("Income").category.empty());
    flow.send("triggers.move\tIncome\tOil\t0");
    CHECK(flow.trigger("Income").position == 0);
    flow.send("triggers.category.rename\tOil\tPetroleum");
    CHECK(flow.trigger("Strait fighting").category == "Petroleum");

    // Checker errors: on their line, with where they are in the trigger's text.
    flow.send("triggers.line.add\tIncome\tactions/3\tset Missing = 1");
    CHECK(flow.map().triggerErrors == 1);
    CHECK(flow.line("Income", "actions/3").error.find("Missing") != std::string::npos);
    const auto errors = flow.reader->get_all<MapTriggerErrorRow>();
    REQUIRE(errors.size() == 1);
    CHECK(errors.front().linePath == "actions/3");
    CHECK(errors.front().line == 11);  // in the trigger's own text
    CHECK(errors.front().subject == "Income");
    // Play refuses while there are errors.
    flow.send("maps.user\t" + argument(flow.saved));
    CHECK(flow.refused("map.play").substr(0, 26) == "the triggers have errors: ");
    flow.send("triggers.line.delete\tIncome\tactions/3");
    CHECK(flow.map().triggerErrors == 0);

    // The text view: applied, or refused with where; an answer in map_trigger_apply.
    const auto text = flow.trigger("Income").text;
    auto changed = text;
    changed.replace(changed.find("time.every(5)"), 13, "time.every(10)");
    flow.send("triggers.set_text\tIncome\t" + argument(changed));
    CHECK(flow.trigger("Income").text == changed);
    CHECK(flow.reader->get<MapTriggerApplyRow>(1).ok);
    const auto serial = flow.reader->get<MapTriggerApplyRow>(1).serial;
    CHECK(flow.refused("triggers.set_text\tIncome\t" +
                       argument("trigger \"Income\" {\n  events {\n    time.every(\n  }\n}\n"))
              .substr(0, 18) == "error:bad_argument");
    const auto apply = flow.reader->get<MapTriggerApplyRow>(1);
    CHECK(apply.serial == serial + 1);
    CHECK_FALSE(apply.ok);
    CHECK(apply.triggerName == "Income");
    CHECK(apply.line == 3);
    CHECK(flow.trigger("Income").text == changed);  // nothing changed

    // Undo goes back through every step, to the map as it was opened; redo forward again.
    const auto steps = flow.map().undoCount;
    const auto finalText = flow.trigger("Income").text;
    for (int step = 0; step < steps; ++step) {
        flow.send("map.undo");
    }
    CHECK(flow.reader->count<MapTriggerRow>() == 0);
    CHECK(flow.reader->count<MapTriggerCategoryRow>() == 0);
    CHECK_FALSE(flow.map().edited);
    for (int step = 0; step < steps; ++step) {
        flow.send("map.redo");
    }
    CHECK(flow.trigger("Income").text == finalText);
}

TEST_CASE("Triggers: a chain of or (and of and) reads flat, a mix keeps its parentheses") {
    TriggerFlow flow("end-editor-triggers-flat-or");
    flow.send("triggers.add\t\tAreas");
    flow.send("triggers.line.add\tAreas\tevents/0\tobject.did_die()");
    const std::string inArea = "area.contains(area(\"Water Area 1\"), event.object())";
    flow.send("triggers.line.add\tAreas\tconditions/0\t" + inArea + " or " + inArea + " or " + inArea);
    flow.send("triggers.line.add\tAreas\tconditions/1\tobject.is_structure(event.object()) and not " + inArea +
              " and 1 < 2");
    flow.send("triggers.line.add\tAreas\tconditions/2\t(" + inArea + " or 1 < 2) and " + inArea);
    CHECK(flow.map().triggerErrors == 0);
    const std::string phrase = "(Area \"Water Area 1\") contains Triggering object";
    CHECK(flow.line("Areas", "conditions/0").phrase == phrase + " or " + phrase + " or " + phrase);
    CHECK(flow.line("Areas", "conditions/1").phrase ==
          "Triggering object is a structure and not (" + phrase + ") and (1 < 2)");
    CHECK(flow.line("Areas", "conditions/2").phrase == "(" + phrase + " or (1 < 2)) and " + phrase);
    // Every operand still has its own parts and paths: a click opens the right argument (the last area's).
    bool rightmost = false;
    for (const auto& part: flow.parts(flow.line("Areas", "conditions/0").id)) {
        rightmost = rightmost || part.path.ends_with("/right/argument/0");
    }
    CHECK(rightmost);
}

TEST_CASE("Triggers: the \"?\" help of the engine terms, from the core, and the engine's names as presets") {
    TriggerFlow flow("end-editor-triggers-help");
    flow.send("triggers.add\t\tDeaths");
    flow.send("triggers.line.add\tDeaths\tevents/0\tobject.did_die()");
    flow.send("triggers.line.add\tDeaths\tevents/1\tobject.did_destroy()");
    flow.send("triggers.line.add\tDeaths\tconditions/0\tobject.is_kind_of(event.object(), kind_of(\"STRUCTURE\"))");
    flow.send("triggers.line.add\tDeaths\tconditions/1\tarea.contains(area(\"Water Area 1\"), event.object())");
    flow.send("triggers.line.add\tDeaths\tactions/0\tmessage.all(\"gone\")");
    flow.send(
        "triggers.line.add\tDeaths\tactions/1\tradar.create_event(event.object(), radar_event_type(\"INFORMATION\"))");
    CHECK(flow.map().triggerErrors == 0);

    // Each line: the help of the engine terms it uses, each once ("?" in both clients).
    const auto didDie = flow.line("Deaths", "events/0");
    CHECK(didDie.help.starts_with("object.did_die: An object has died: Object::onDie"));
    CHECK(didDie.help.find("already counts the object as dead") != std::string::npos);
    CHECK(didDie.help.find("still whole and on the map") != std::string::npos);
    CHECK(didDie.help.find("debris") != std::string::npos);
    CHECK(flow.line("Deaths", "events/1").help.starts_with("object.did_destroy: "));
    const auto kindOf = flow.line("Deaths", "conditions/0");
    CHECK(kindOf.help.starts_with("object.is_kind_of: KindOf: "));
    CHECK(kindOf.help.find("\n\nkind_of: ") == std::string::npos);  // the same term, written once
    // The Hormuz set's terms (END-TRIGGERS-DESIGN.md 13): the area and its test, the message.
    const auto contains = flow.line("Deaths", "conditions/1");
    CHECK(contains.help.starts_with("area.contains: Whether the object's position is inside the area"));
    CHECK(contains.help.find("PolygonTrigger::pointInTrigger") != std::string::npos);
    CHECK(contains.help.find("\n\narea: An area: a polygon trigger of the map") != std::string::npos);
    CHECK(flow.line("Deaths", "actions/0").help.starts_with("message.all: A message line on every player's screen"));
    CHECK(flow.line("Deaths", "actions/0").help.find("DISPLAY_TEXT") != std::string::npos);
    // The KindOf argument: its type's help on its part (the argument dialog's "?").
    bool kindOfPart = false;
    for (const auto& part: flow.parts(kindOf.id)) {
        if (part.valueType == "kind_of") {
            kindOfPart = true;
            CHECK(part.help.starts_with("KindOf: "));
        } else if (part.valueType == "area") {
            CHECK(part.help.starts_with("An area: "));
        } else {
            CHECK(part.help.empty());
        }
    }
    CHECK(kindOfPart);
    // The radar event (END-TRIGGERS-DESIGN.md 13.2): the action and its RadarEventType, each with its help.
    const auto radar = flow.line("Deaths", "actions/1");
    CHECK(radar.help.starts_with("radar.create_event: A radar event: a pulsing mark on every player's radar"));
    CHECK(radar.help.find("OBJECT_CREATE_RADAR_EVENT") != std::string::npos);
    CHECK(radar.help.find("\n\nradar_event_type: RadarEventType: ") != std::string::npos);
    bool radarEventTypePart = false;
    for (const auto& part: flow.parts(radar.id)) {
        if (part.valueType == "radar_event_type") {
            radarEventTypePart = true;
            CHECK(part.help.starts_with("RadarEventType: "));
        }
    }
    CHECK(radarEventTypePart);
    // A line turned off keeps its help.
    flow.send("triggers.line.enable\tDeaths\tevents/1\t0");
    CHECK_FALSE(flow.line("Deaths", "events/1").enabled);
    CHECK(flow.line("Deaths", "events/1").help.starts_with("object.did_destroy: "));

    // The function table for the pickers: the help of every engine term.
    using namespace sqlite_orm;
    const auto functions = flow.reader->get_all<TriggerFunctionRow>();
    int helped = 0;
    for (const auto& function: functions) {
        if (!function.help.empty()) {
            ++helped;
        }
        if (function.functionId == "event.kill_scored") {
            CHECK(function.help.find("ScoreKeeper::addObjectDestroyed") != std::string::npos);
        }
        if (function.functionId == "oil.show_income" || function.functionId == "oil.hide_income") {
            CHECK(function.help.find("OIL_DERRICK_INCOME_DISPLAY") != std::string::npos);
        }
        if (function.functionId == "oil.set_income") {
            CHECK(function.help.starts_with("DepositAmount: "));
        }
        // Not engine terms: the trigger system's own events, math and triggers.
        if (function.functionId == "time.every" || function.functionId == "map.init" || function.functionId == "min" ||
            function.functionId == "max" || function.functionId == "clamp" || function.functionId == "trigger" ||
            function.functionId == "trigger.enable") {
            CHECK(function.help.empty());
        }
        CHECK(function.functionId != "unit.dies");
        if (function.functionId == "radar.create_event") {
            CHECK(function.help.find("Radar::createEvent") != std::string::npos);
        }
    }
    // object.create is in both pickers: a value (an object) and an action line, the same function; player.defeat
    // and the five orders only among the actions; the calls about a player (side, player.side, difficulty,
    // player.difficulty, player.are_allies) and fixed(n) of the decimal numbers among the values; wait among the
    // actions; the event object.did_finish_fight, object.facing_angle, object.current_waypoint and the two angle
    // conversions; the six actions of what one computer hears and sees (sound.play, sound.play_for, sound.play_at,
    // music.play, music.restore, camera.move_to); the general's levels (player.did_gain_level, event.player,
    // player.level, object.set_max_health, object.set_damage_bonus); a hero map's money (player.add_money,
    // player.money, player.set_cash_bounty); a hero map's shop (object.did_buy_item, object.item_charges); a dead
    // hero's items (player.take_inventory, player.give_inventory); the selection of an object for its player
    // (object.select).
    CHECK(helped == 73);
    std::vector<std::pair<std::string, std::string>> objectCreateRows;
    std::vector<std::pair<std::string, std::string>> defeatPlayerRows;
    std::vector<std::pair<std::string, std::string>> orderRows;
    std::vector<std::pair<std::string, std::string>> clientEffectRows;
    for (const auto& function: functions) {
        if (function.functionId == "object.create") {
            objectCreateRows.emplace_back(function.kind, function.returnType);
        }
        if (function.functionId == "player.defeat") {
            defeatPlayerRows.emplace_back(function.kind, function.returnType);
        }
        if (function.functionId == "object.attack" || function.functionId == "object.stop" ||
            function.functionId == "object.move_to" || function.functionId == "object.attack_move_to" ||
            function.functionId == "object.attack_move_path") {
            orderRows.emplace_back(function.kind, function.returnType);
        }
        if (function.functionId.starts_with("sound.") || function.functionId.starts_with("music.") ||
            function.functionId.starts_with("camera.")) {
            clientEffectRows.emplace_back(function.functionId, function.kind);
        }
    }
    const std::vector<std::pair<std::string, std::string>> expectedObjectCreateRows{{"call", "object"}, {"action", ""}};
    CHECK(objectCreateRows == expectedObjectCreateRows);
    const std::vector<std::pair<std::string, std::string>> expectedDefeatPlayerRows{{"action", ""}};
    CHECK(defeatPlayerRows == expectedDefeatPlayerRows);
    const std::vector<std::pair<std::string, std::string>> expectedOrderRows{{"action", ""},
                                                                             {"action", ""},
                                                                             {"action", ""},
                                                                             {"action", ""},
                                                                             {"action", ""}};
    CHECK(orderRows == expectedOrderRows);
    const std::vector<std::pair<std::string, std::string>> expectedClientEffectRows{{"sound.play", "action"},
                                                                                    {"sound.play_for", "action"},
                                                                                    {"sound.play_at", "action"},
                                                                                    {"music.play", "action"},
                                                                                    {"music.restore", "action"},
                                                                                    {"camera.move_to", "action"}};
    CHECK(clientEffectRows == expectedClientEffectRows);

    // The argument dialog's presets: every engine name of the four enumerations, in its order.
    const auto presets = [&](const std::string& valueType) {
        return flow.reader->get_all<MapTriggerPresetRow>(where(c(&MapTriggerPresetRow::valueType) == valueType),
                                                         order_by(&MapTriggerPresetRow::id));
    };
    const auto kindOfPresets = presets("kind_of");
    REQUIRE(kindOfPresets.size() == 117);
    CHECK(kindOfPresets.at(7).label == "STRUCTURE");
    CHECK(kindOfPresets.at(7).textForm == "kind_of(\"STRUCTURE\")");
    CHECK(presets("object_status").size() == 45);
    CHECK(presets("death_type").size() == 22);
    CHECK(presets("death_type").front().textForm == "death_type(\"NORMAL\")");
    CHECK(presets("death_type").back().textForm == "death_type(\"SWALLOWED\")");
    CHECK(presets("radar_event_type").size() == 10);
    CHECK(presets("radar_event_type").at(3).textForm == "radar_event_type(\"INFORMATION\")");
    // The difficulties in the engine's order, and the sides of the game's playable factions, each once, in the file's
    // order (no civilians: not a playable side).
    std::vector<std::string> difficultyTextForms;
    for (const auto& preset: presets("difficulty")) {
        difficultyTextForms.push_back(preset.textForm);
    }
    const std::vector<std::string> expectedDifficultyTextForms{"difficulty(\"easy\")",
                                                               "difficulty(\"medium\")",
                                                               "difficulty(\"hard\")"};
    CHECK(difficultyTextForms == expectedDifficultyTextForms);
    std::vector<std::pair<std::string, std::string>> sidePresets;
    for (const auto& preset: presets("side")) {
        sidePresets.emplace_back(preset.label, preset.textForm);
    }
    const std::vector<std::pair<std::string, std::string>> expectedSidePresets{
        {"America", "side(\"America\")"},
        {"AmericaLaserGeneral", "side(\"AmericaLaserGeneral\")"},
        {"China", "side(\"China\")"}};
    CHECK(sidePresets == expectedSidePresets);

    // The checker knows the game's sides: a playable faction's side is clean, another name is an error on its line.
    flow.send("triggers.line.add\tDeaths\tconditions/2\tplayer.side(object.controlling_player(event.object())) == "
              "side(\"AmericaLaserGeneral\")");
    CHECK(flow.map().triggerErrors == 0);
    flow.send("triggers.line.add\tDeaths\tconditions/3\tplayer.side(object.controlling_player(event.object())) == "
              "side(\"Civilian\")");
    CHECK(flow.map().triggerErrors == 1);
    CHECK(flow.line("Deaths", "conditions/3").error.find("no side 'Civilian'") != std::string::npos);
}

TEST_CASE("Triggers: saved as an END map, undone, saved again byte for byte; opened again the same") {
    TriggerFlow flow("end-editor-triggers-save");
    for (const auto& step: buildSteps) {
        flow.send(step);
    }
    flow.send("triggers.initial.set\tDepositAmount[object_type(\"TestDerrick\")]\t300");
    // Save writes only END maps: an EA .map is refused before anything runs.
    CHECK(flow.refused("map.save\t" + argument(flow.saved / "plain.map")) ==
          "error:bad_argument map.save writes an END map: the file name ends in .endmap (an EA .map is only opened, "
          "never written)");
    CHECK_FALSE(std::filesystem::exists(flow.saved / "plain.map"));
    const auto first = flow.saved / "first.endmap";
    flow.send("map.save\t" + argument(first));
    CHECK_FALSE(flow.map().edited);
    flow.send("triggers.line.add\tOil income\tactions/0\t// later");
    CHECK(flow.map().edited);
    flow.send("map.undo");
    CHECK_FALSE(flow.map().edited);
    const auto second = flow.saved / "second.endmap";
    flow.send("map.save\t" + argument(second));
    CHECK(readFile(first) == readFile(second));

    // The file's trigger tables.
    const end_map::EndMapReader endMapReader;
    auto read = endMapReader.read(readFile(first));
    REQUIRE(std::holds_alternative<end_map::MapContent>(read));
    const auto& content = std::get<end_map::MapContent>(read);
    REQUIRE(content.triggerCategories.size() == 1);
    CHECK(content.triggerCategories.front().name == "Oil");
    REQUIRE(content.triggerVariables.size() == 2);
    CHECK(content.triggerVariables.at(1).name == "TensionLevel");
    CHECK(content.triggerVariables.at(1).type == "integer");
    CHECK(content.triggerVariables.at(1).initialValue == "0");
    REQUIRE(content.triggers.size() == 2);
    CHECK(content.triggers.at(0).name == "Oil income");
    CHECK(content.triggers.at(0).category == "Oil");
    CHECK(content.triggers.at(0).text == flow.trigger("Oil income").text);
    REQUIRE(content.predefinedInitials.size() == 1);
    CHECK(content.predefinedInitials.front().variable == "DepositAmount[object_type(\"TestDerrick\")]");
    CHECK(content.predefinedInitials.front().value == "300");

    // Opened again: the same set; saved again: the same file.
    const auto text = flow.trigger("Strait fighting").text;
    flow.open(first.string());
    CHECK(flow.trigger("Strait fighting").text == text);
    CHECK(flow.predefined("DepositAmount[object_type(\"TestDerrick\")]")->initialValue == "300");
    CHECK_FALSE(flow.map().edited);
    const auto third = flow.saved / "third.endmap";
    flow.send("map.save\t" + argument(third));
    CHECK(readFile(third) == readFile(first));
}

TEST_CASE("Triggers: purple predefined initial values, on and off") {
    TriggerFlow flow("end-editor-triggers-purple");
    const std::string derrick = "DepositAmount[object_type(\"TestDerrick\")]";
    const std::string reskin = "DepositAmount[object_type(\"TestDerrickReskin\")]";
    // Every type with an oil income is listed with its INI value; none is purple.
    auto row = flow.predefined(derrick);
    REQUIRE(row);
    CHECK(row->label == "TestDerrick");
    CHECK(row->defaultValue == "200");
    CHECK(row->initialValue.empty());
    CHECK_FALSE(row->purple);
    CHECK(flow.predefined(reskin)->defaultValue == "0");
    CHECK_FALSE(flow.predefined("DepositAmount[object_type(\"TestTank\")]"));

    const auto before = flow.map().undoCount;
    flow.send("triggers.initial.set\t" + derrick + "\t300");
    row = flow.predefined(derrick);
    CHECK(row->initialValue == "300");
    CHECK(row->purple);
    CHECK(flow.map().undoCount == before + 1);
    // Back to the INI value: nothing stored, not purple.
    flow.send("triggers.initial.set\t" + derrick + "\t200");
    row = flow.predefined(derrick);
    CHECK(row->initialValue.empty());
    CHECK_FALSE(row->purple);
    CHECK(flow.map().undoCount == before + 2);
    flow.send("map.undo");
    CHECK(flow.predefined(derrick)->purple);
    flow.send("map.undo");
    CHECK_FALSE(flow.predefined(derrick)->purple);
    CHECK(flow.refused("triggers.initial.clear\t" + derrick) == derrick + " has no initial value on this map");
    CHECK(flow.refused("triggers.initial.set\tTension\t1") == "Not a predefined variable: Tension");
    // A key the game does not have is listed from the map, with an error.
    flow.send("triggers.initial.set\tDepositAmount[object_type(\"NoSuchType\")]\t5");
    const auto unknown = flow.predefined("DepositAmount[object_type(\"NoSuchType\")]");
    REQUIRE(unknown);
    CHECK(unknown->purple);
    CHECK_FALSE(unknown->error.empty());
    CHECK(flow.map().triggerErrors == 1);
    flow.send("triggers.initial.clear\tDepositAmount[object_type(\"NoSuchType\")]");
    CHECK(flow.map().triggerErrors == 0);
}

TEST_CASE("Triggers: the last test play's runtime errors from its play.log, on the triggers and lines") {
    TriggerFlow flow("end-editor-triggers-play-errors");
    for (const auto& step: buildSteps) {
        flow.send(step);
    }
    const std::string oilName = "Нефть «доход»";
    flow.send("triggers.add\tOil\t" + oilName);
    flow.send("triggers.line.add\t" + oilName + "\tevents/0\ttime.every(1)");
    flow.send("triggers.line.add\t" + oilName + "\tactions/0\tset TensionPoints = TensionPoints * 1000000");
    REQUIRE(flow.map().triggerErrors == 0);
    const auto runErrors = [&] {
        return flow.reader->get_all<MapTriggerRunErrorRow>(sqlite_orm::order_by(&MapTriggerRunErrorRow::id));
    };
    CHECK(runErrors().empty());
    CHECK_FALSE(flow.trigger("Oil income").failed);

    // A play.log as the game writes it: other output, a line of a trigger in an if's then, one of
    // the UTF-8 trigger (a Windows line end), a cut line, a start value's, one of a trigger the
    // map does not have (renamed since).
    const auto log = flow.saved / "play.log";
    std::ofstream(log, std::ios::binary)
        << "TEST_MAP start map='x'\n"
        << "TRIGGER_ERROR frame=150 trigger=\"Oil income\" path=actions/2/then/0 line=8 column=7 length=36 "
           "kind=out_of_range message=\"Trigger \\\"Oil income\\\" failed: value out of range in actions/2/then/0\"\n"
        << "TRIGGER_ERROR frame=30 trigger=\"" << oilName
        << "\" path=actions/0 line=6 column=9 length=40 kind=overflow message=\"Trigger \\\"" << oilName
        << "\\\" failed: integer overflow in actions/0\"\r\n"
        << "TRIGGER_ERROR frame=31 trigger=\"Oil inc\n"
        << "TRIGGER_ERROR frame=0 trigger=\"\" path=variables/1 line=1 column=1 length=3 kind=division_by_zero "
           "message=\"The start values failed: division by zero in variables/1\"\n"
        << "TRIGGER_ERROR frame=60 trigger=\"Gone\" path=actions/0 line=4 column=5 length=6 kind=overflow "
           "message=\"Trigger \\\"Gone\\\" failed\"";
    flow.send("play.read_log\t" + argument(log));
    auto rows = runErrors();
    REQUIRE(rows.size() == 4);
    const auto income = flow.trigger("Oil income");
    CHECK(income.failed);
    CHECK(rows.at(0).triggerId == income.id);
    CHECK(rows.at(0).triggerName == "Oil income");
    CHECK(rows.at(0).subject == "Oil income");
    CHECK(rows.at(0).linePath == "actions/2/then/0");
    CHECK(rows.at(0).line == 8);
    CHECK(rows.at(0).column == 7);
    CHECK(rows.at(0).length == 36);
    CHECK(rows.at(0).frame == 150);
    CHECK(rows.at(0).kind == "out_of_range");
    CHECK(rows.at(0).message == "Trigger \"Oil income\" failed: value out of range in actions/2/then/0");
    // The failing line: its row, red with the message; the other lines are not.
    const auto failing = flow.line("Oil income", "actions/2/then/0");
    CHECK(rows.at(0).lineId == failing.id);
    CHECK(failing.runError == rows.at(0).message);
    CHECK(failing.text == "oil.set_income(object_type(\"\"), 500)");
    for (const auto& line: flow.lines("Oil income")) {
        if (line.id != failing.id) {
            CHECK(line.runError.empty());
        }
    }
    CHECK(rows.at(1).triggerId == flow.trigger(oilName).id);
    CHECK(rows.at(1).lineId == flow.line(oilName, "actions/0").id);
    CHECK(flow.line(oilName, "actions/0").runError ==
          "Trigger \"" + oilName + "\" failed: integer overflow in actions/0");
    CHECK(flow.trigger(oilName).failed);
    CHECK_FALSE(flow.trigger("Strait fighting").failed);
    // A start value: about the variable, no trigger.
    CHECK(rows.at(2).triggerId == 0);
    CHECK(rows.at(2).subject == "TensionLevel");
    CHECK(rows.at(2).kind == "division_by_zero");
    // A trigger the map does not have: listed, about nothing that is there.
    CHECK(rows.at(3).triggerId == 0);
    CHECK(rows.at(3).lineId == 0);
    CHECK(rows.at(3).subject == "Gone");

    // What the agent server answers (GET /map/triggers, /map/triggers/<name>).
    const agent::StoreTriggerReader storeTriggerReader(*flow.reader);
    const auto triggerOverview = storeTriggerReader.triggerOverview();
    CHECK(triggerOverview.triggerRunErrors.size() == 4);
    CHECK(triggerOverview.triggerRunErrors.at(2).subject == "TensionLevel");
    const auto triggerDetail = storeTriggerReader.triggerDetail("Oil income");
    REQUIRE(triggerDetail);
    CHECK(triggerDetail->failed);
    REQUIRE(triggerDetail->triggerRunErrors.size() == 1);
    CHECK(triggerDetail->triggerRunErrors.front().linePath == "actions/2/then/0");
    CHECK(std::count_if(triggerDetail->triggerLines.begin(), triggerDetail->triggerLines.end(), [](const auto& line) {
              return !line.runError.empty();
          }) == 1);

    // An edit publishes the triggers again: the marks stay (the last test play is still the last).
    flow.send("triggers.comment\tOil income\tEdited after the play");
    CHECK(flow.trigger("Oil income").failed);
    CHECK(flow.line("Oil income", "actions/2/then/0").runError == rows.at(0).message);
    CHECK(runErrors().size() == 4);

    // A log without errors: none any more.
    const auto clean = flow.saved / "clean.log";
    std::ofstream(clean, std::ios::binary) << "TEST_MAP ok frames=30\n";
    flow.send("play.read_log\t" + argument(clean));
    CHECK(runErrors().empty());
    CHECK_FALSE(flow.trigger("Oil income").failed);
    CHECK(flow.line("Oil income", "actions/2/then/0").runError.empty());
    CHECK(flow.refused("play.read_log\t" + argument(flow.saved / "none.log")).starts_with("error:no_such_file"));
    CHECK(flow.refused("play.read_log").starts_with("error:missing_argument"));

#ifndef _WIN32
    // Play: the new test play's play.log is followed while the game runs, the errors of the last one
    // are gone. The stand-in game writes one TRIGGER_ERROR line to its error output, as the game does.
    flow.send("play.read_log\t" + argument(log));
    REQUIRE(runErrors().size() == 4);
    flow.send("maps.user\t" + argument(flow.saved / "Maps"));
    const auto app = flow.saved / "Errors.app";
    std::filesystem::create_directories(app / "Contents" / "MacOS");
    const auto script = app / "Contents" / "MacOS" / "run.sh";
    std::ofstream(script) << "#!/bin/sh\n"
                          << "echo 'TEST_MAP start'\n"
                          << "printf '%s\\n' 'TRIGGER_ERROR frame=300 trigger=\"Strait fighting\" path=conditions/0 "
                             "line=6 column=5 length=44 kind=no_such_entry message=\"no such entry\"' >&2\n"
                          << "sleep 1\nexit 0\n";
    std::filesystem::permissions(script, std::filesystem::perms::owner_all);
    flow.send("play.app\t" + argument(app));
    flow.send("map.play");
    CHECK(flow.reader->get<PlayRow>(1).state == "running");
    const auto start = std::chrono::steady_clock::now();
    while ((flow.reader->get<PlayRow>(1).state == "running" || runErrors().size() != 1) &&
           std::chrono::steady_clock::now() - start < std::chrono::seconds(20)) {
        end_editor_update();
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    rows = runErrors();
    REQUIRE(rows.size() == 1);
    CHECK(rows.front().triggerName == "Strait fighting");
    CHECK(rows.front().kind == "no_such_entry");
    CHECK(rows.front().lineId == flow.line("Strait fighting", "conditions/0").id);
    CHECK(flow.trigger("Strait fighting").failed);
    CHECK_FALSE(flow.trigger("Oil income").failed);
    CHECK(flow.line("Strait fighting", "conditions/0").runError == "no such entry");
#endif

    // Another map (here the same one opened again): the errors were of the map before.
    flow.send("play.read_log\t" + argument(log));
    REQUIRE_FALSE(runErrors().empty());
    flow.open("maps/test map/test map.map");
    CHECK(runErrors().empty());
}

TEST_CASE("Triggers: the agent server's requests") {
    const agent::RequestParser requestParser;
    auto parsed = requestParser.parse(agent::Method::get, "/map/triggers/Oil%20income", "");
    REQUIRE(std::holds_alternative<agent::Request>(parsed));
    CHECK(std::get<agent::GetTrigger>(std::get<agent::Request>(parsed)).name == "Oil income");
    parsed = requestParser.parse(agent::Method::get, "/map/triggers", "");
    CHECK(std::holds_alternative<agent::GetTriggers>(std::get<agent::Request>(parsed)));
    parsed = requestParser.parse(agent::Method::get, "/map/triggers.etg", "");
    CHECK(std::holds_alternative<agent::GetTriggerSet>(std::get<agent::Request>(parsed)));
    parsed = requestParser.parse(agent::Method::get, "/triggers/functions?search=oil", "");
    CHECK(std::get<agent::GetTriggerFunctions>(std::get<agent::Request>(parsed)).search == "oil");
    parsed = requestParser.parse(agent::Method::post, "/map/triggers", "");
    CHECK(std::get<agent::Refusal>(parsed).status == 405);
}

TEST_CASE("Triggers: the run order is one list for the map, kept by every command, the text and the file") {
    TriggerFlow flow("end-editor-triggers-order");
    const auto order = [&] {
        std::vector<std::string> names;
        for (const auto& row: flow.reader->get_all<MapTriggerRow>(sqlite_orm::order_by(&MapTriggerRow::position))) {
            names.push_back(row.name);
        }
        return names;
    };
    // Added one by one across categories: they run in the order they were added.
    flow.send("triggers.category.add\tTension");
    flow.send("triggers.category.add\tOil");
    flow.send("triggers.add\tOil\tShow the income");
    flow.send("triggers.add\tTension\tFighting");
    flow.send("triggers.add\tTension\tCalm");
    flow.send("triggers.add\tOil\tOil price");
    flow.send("triggers.add\t\tLoose");
    CHECK(order() == std::vector<std::string>{"Show the income", "Fighting", "Calm", "Oil price", "Loose"});

    // Moved in the run order, past triggers of other categories; each one undo step.
    const auto steps = flow.map().undoCount;
    flow.send("triggers.run_order\tOil price\t1");
    CHECK(order() == std::vector<std::string>{"Show the income", "Oil price", "Fighting", "Calm", "Loose"});
    CHECK(flow.trigger("Oil price").category == "Oil");
    CHECK(flow.map().undoCount == steps + 1);
    flow.send("triggers.run_order\tShow the income\t99");  // past the end: the last
    CHECK(order() == std::vector<std::string>{"Oil price", "Fighting", "Calm", "Loose", "Show the income"});
    CHECK(flow.refused("triggers.run_order\tCalm\t2") == "\"Calm\" runs 3 of 5 already");
    CHECK(flow.refused("triggers.run_order\tNope\t0") == "No trigger \"Nope\"");
    CHECK(flow.refused("triggers.run_order\tCalm\t-1").rfind("error:bad_argument", 0) == 0);
    flow.send("map.undo");
    flow.send("map.undo");
    CHECK(order() == std::vector<std::string>{"Show the income", "Fighting", "Calm", "Oil price", "Loose"});

    // The whole set as text, in a written order across categories: kept as written.
    const std::string text = "etg 1\n"
                             "\n"
                             "category \"Tension\"\n"
                             "category \"Oil\"\n"
                             "\n"
                             "variable integer TensionPoints = 0\n"
                             "\n"
                             "trigger \"Show the income\" category \"Oil\" {\n"
                             "  events {\n  }\n  actions {\n  }\n"
                             "}\n"
                             "\n"
                             "trigger \"Fighting\" category \"Tension\" {\n"
                             "  events {\n  }\n  actions {\n  }\n"
                             "}\n"
                             "\n"
                             "trigger \"Calm\" category \"Tension\" {\n"
                             "  events {\n"
                             "    time.every(10)\n"
                             "  }\n"
                             "  actions {\n"
                             "    set TensionPoints = max(0, TensionPoints - 5)\n"
                             "  }\n"
                             "}\n"
                             "\n"
                             "trigger \"Oil price\" category \"Oil\" {\n"
                             "  events {\n  }\n  actions {\n  }\n"
                             "}\n"
                             "\n"
                             "trigger \"Crisis\" category \"Tension\" {\n"
                             "  events {\n  }\n  actions {\n  }\n"
                             "}\n";
    const auto before = flow.map().undoCount;
    CHECK(flow.refused("triggers.set_all_text\t" + argument(text)).empty());
    CHECK(flow.map().undoCount == before + 1);
    CHECK(order() == std::vector<std::string>{"Show the income", "Fighting", "Calm", "Oil price", "Crisis"});
    // The text reads back as it was written (it is canonical), order and all.
    CHECK(flow.reader->get_all<MapTriggerVariableRow>().size() == 1);
    agent::StoreTriggerReader storeTriggerReader(*flow.reader);
    const auto overview = storeTriggerReader.triggerOverview();
    CHECK(overview.triggerSummaries.at(3).name == "Oil price");
    CHECK(overview.triggerSummaries.at(3).runOrder == 3);
    // Refused, nothing changed: a text that does not parse, a comment outside the triggers, a name
    // twice, a category the text does not list.
    CHECK(flow.refused("triggers.set_all_text\tetg 1\\ntrigger {").rfind("error:bad_argument The text:", 0) == 0);
    CHECK(flow.refused("triggers.set_all_text\tetg 1\\n// note\\ncategory \"A\"\\n") ==
          "The map file has no place for a comment outside a trigger: put it inside one (its first lines are the "
          "trigger's comment)");
    CHECK(flow.refused("triggers.set_all_text\tetg 1\\ntrigger \"A\" {\\n  events {\\n  }\\n  actions {\\n  "
                       "}\\n}\\ntrigger \"A\" {\\n  events {\\n  }\\n  actions {\\n  }\\n}\\n") ==
          "The trigger \"A\" is there twice");
    CHECK(flow.refused("triggers.set_all_text\tetg 1\\ntrigger \"A\" category \"B\" {\\n  events {\\n  }\\n  actions "
                       "{\\n  }\\n}\\n") == "The trigger \"A\" is in the category \"B\", which the text does not list");
    CHECK(order() == std::vector<std::string>{"Show the income", "Fighting", "Calm", "Oil price", "Crisis"});

    // Saved: the file's rows in the run order; opened again the same.
    const auto path = flow.saved / "order.endmap";
    flow.send("map.save\t" + argument(path));
    const auto content = endMapContent(path);
    std::vector<std::string> rows;
    for (const auto& triggerRow: content.triggers) {
        rows.push_back(triggerRow.name);
    }
    CHECK(rows == std::vector<std::string>{"Show the income", "Fighting", "Calm", "Oil price", "Crisis"});
    flow.open(path.string());
    CHECK(order() == std::vector<std::string>{"Show the income", "Fighting", "Calm", "Oil price", "Crisis"});
    // The whole set undone back in one step.
    flow.open("maps/test map/test map.map");
    flow.send("triggers.set_all_text\t" + argument(text));
    flow.send("map.undo");
    CHECK(order().empty());
}

TEST_CASE("EditorCore", "[triggerPresets]") {
    TriggerFlow flow("end-editor-triggers-object-presets");
    using namespace sqlite_orm;
    const auto objectPresets =
        flow.reader->get_all<MapTriggerPresetRow>(where(c(&MapTriggerPresetRow::valueType) == std::string("object")),
                                                  order_by(&MapTriggerPresetRow::id));
    // No object, then each placed object of the map that has a name (the test map's tree "Oak"): the
    // picker of object_named's names (END-SANDWORM-PLAN.md 9.2).
    REQUIRE(objectPresets.size() == 2);
    CHECK(objectPresets.at(0).label == "No object");
    CHECK(objectPresets.at(0).textForm == "no_object()");
    CHECK(objectPresets.at(1).label == "Oak");
    CHECK(objectPresets.at(1).textForm == "object_named(\"Oak\")");
    // No position, then each waypoint of the map (the test map's start position Player_1_Start): the picker of
    // waypoint's names.
    const auto positionPresets =
        flow.reader->get_all<MapTriggerPresetRow>(where(c(&MapTriggerPresetRow::valueType) == std::string("position")),
                                                  order_by(&MapTriggerPresetRow::id));
    REQUIRE(positionPresets.size() == 2);
    CHECK(positionPresets.at(0).label == "No position");
    CHECK(positionPresets.at(0).textForm == "no_position()");
    CHECK(positionPresets.at(1).label == "Player_1_Start");
    CHECK(positionPresets.at(1).textForm == "waypoint(\"Player_1_Start\")");
}

TEST_CASE("EditorCore", "[checkTriggers]") {
    TriggerFlow flow("end-editor-triggers-object-names");
    flow.send("triggers.variable.add\tCreature\tobject\tno_object()");
    flow.send("triggers.add\t\tFind");
    flow.send("triggers.line.add\tFind\tevents/0\tmap.init()");
    SECTION("object_named of a placed object's name checks clean") {
        flow.send("triggers.line.add\tFind\tactions/0\tset Creature = object_named(\"Oak\")");
        CHECK(flow.map().triggerErrors == 0);
        CHECK(flow.line("Find", "actions/0").error.empty());
    }
    SECTION("object_named of a name no placed object has is an error at its line") {
        flow.send("triggers.line.add\tFind\tactions/0\tset Creature = object_named(\"Elm\")");
        CHECK(flow.map().triggerErrors == 1);
        CHECK(flow.line("Find", "actions/0").error.find("no object named 'Elm'") != std::string::npos);
    }
    SECTION("waypoint of a waypoint of the map checks clean, also as a position variable's initial value") {
        flow.send("triggers.variable.add\tStart\tposition\twaypoint(\"Player_1_Start\")");
        flow.send("triggers.line.add\tFind\tactions/0\tset Start = waypoint(\"Player_1_Start\")");
        CHECK(flow.map().triggerErrors == 0);
        CHECK(flow.line("Find", "actions/0").error.empty());
    }
    SECTION("waypoint of a name no waypoint has is an error at its line") {
        flow.send("triggers.variable.add\tStart\tposition\tno_position()");
        flow.send("triggers.line.add\tFind\tactions/0\tset Start = waypoint(\"Player_9_Start\")");
        CHECK(flow.map().triggerErrors == 1);
        CHECK(flow.line("Find", "actions/0").error.find("no waypoint 'Player_9_Start'") != std::string::npos);
    }
}

TEST_CASE("PhraseBuilder", "[appendArgument]") {
    // Decimal numbers (END-SANDWORM-PLAN.md 5.5): a fixed variable, its literals as written, and the operands of a
    // fixed operation, also a negation and an integer literal next to a fixed number, are fixed slots.
    TriggerFlow flow("end-editor-triggers-fixed");
    flow.send("triggers.variable.add\tPause\tfixed\t1.5");
    flow.send("triggers.add\t\tThink");
    flow.send("triggers.line.add\tThink\tevents/0\ttime.every(5)");
    flow.send("triggers.line.add\tThink\tactions/0\tset Pause = -Pause * 2 + 0.25");
    CHECK(flow.map().triggerErrors == 0);
    const auto line = flow.line("Think", "actions/0");
    std::vector<std::string> parts;
    for (const auto& part: flow.parts(line.id)) {
        parts.push_back(part.text + "|" + part.path + "|" + part.valueType);
    }
    CHECK(parts == std::vector<std::string>{
                       "Set ||",
                       "Pause|actions/0/variable|fixed",
                       " to ||",
                       "(|actions/0/value|fixed",
                       "-|actions/0/value/left/left|fixed",
                       "Pause|actions/0/value/left/left/operand|fixed",
                       " × |actions/0/value/left|fixed",
                       "2|actions/0/value/left/right|fixed",
                       ") + |actions/0/value|fixed",
                       "0.25|actions/0/value/right|fixed",
                   });
}
