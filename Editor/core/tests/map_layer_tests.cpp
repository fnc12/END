// The map's own objects (map.ini, map.str): the lossless INI text, the string file, and the whole
// flow a user goes through with the mouse (copy a hero, change it, give it another unit's ability,
// make it buildable in a barracks, save, open again) through the C ABI, read from the store like a
// client. The game data is made up here, in the style of the game's INI files.
#include "end_editor/editor_core_c.h"
#include "ini_text.h"
#include "map_strings.h"
#include "storage.h"
#include "temporary_folder.h"
#include "test_commands.h"
#include "test_big_writer.h"
#include "test_map_writer.h"
#include "test_w3d_writer.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <iterator>

using namespace end_editor;
using namespace end_editor_tests;
using Catch::Approx;

namespace {
    std::string readFile(const std::filesystem::path& path) {
        std::ifstream file(path, std::ios::binary);
        return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    }

    bool contains(const std::string& text, const std::string& part) {
        return text.find(part) != std::string::npos;
    }

    constexpr const char* objectsIni = R"(Object TestHero
  Draw = W3DModelDraw ModuleTag_01
    DefaultConditionState
      Model = THero
    End
  End
  DisplayName = OBJECT:TestHero
  Side = America
  EditorSorting = INFANTRY
  BuildCost = 1500
  BuildTime = 20.0
  CommandSet = TestHeroCommandSet
  ButtonImage = SAHero
  KindOf = SELECTABLE INFANTRY HERO
  WeaponSet
    Conditions = None
    Weapon = PRIMARY TestRifle
    Weapon = SECONDARY TestKnife
    AutoChooseSources = SECONDARY NONE
  End
  ArmorSet
    Conditions = None
    Armor = HumanArmor
  End
  Body = ActiveBody ModuleTag_02
    MaxHealth = 200.0
    InitialHealth = 200.0
  End
  Behavior = SpecialAbility ModuleTag_08
    SpecialPowerTemplate = SpecialAbilityTestCharge
  End
End

Object TestSniper
  Draw = W3DModelDraw ModuleTag_01
    DefaultConditionState
      Model = TSniper
    End
  End
  Side = GLA
  CommandSet = TestSniperCommandSet
  WeaponSet
    Conditions = None
    Weapon = PRIMARY TestSniperRifle
    Weapon = SECONDARY TestPilotRifle
    AutoChooseSources = SECONDARY NONE
  End
  Body = ActiveBody ModuleTag_02
    MaxHealth = 120.0
  End
End

Object TestBarracks
  Side = America
  KindOf = STRUCTURE
  CommandSet = TestBarracksCommandSet
End
)";

    constexpr const char* buttonsIni = R"(CommandButton Command_ConstructTestHero
  Command = UNIT_BUILD
  Object = TestHero
  TextLabel = CONTROLBAR:ConstructTestHero
  ButtonImage = SAHero
  ButtonBorderType = BUILD
End
CommandButton Command_TestSnipe
  Command = FIRE_WEAPON
  WeaponSlot = SECONDARY
  Options = NEED_TARGET_ENEMY_OBJECT
  TextLabel = CONTROLBAR:Snipe
End
CommandButton Command_TestKnife
  Command = FIRE_WEAPON
  WeaponSlot = SECONDARY
End
CommandButton Command_TestCharge
  Command = SPECIAL_POWER
  SpecialPower = SpecialAbilityTestCharge
End
CommandButton Command_Stop
  Command = STOP
End
CommandButton Command_Sell
  Command = SELL
End
)";

    constexpr const char* setsIni = R"(CommandSet TestHeroCommandSet
  1 = Command_TestKnife
  2 = Command_TestCharge
  14 = Command_Stop
End
CommandSet TestSniperCommandSet
  1 = Command_TestSnipe
  14 = Command_Stop
End
CommandSet TestBarracksCommandSet
  1 = Command_ConstructTestHero
  14 = Command_Sell
End
)";

    constexpr const char* weaponsIni = R"(Weapon TestRifle
  PrimaryDamage = 125.0   ; per shot
  AttackRange = 200.0
End
Weapon TestKnife
  PrimaryDamage = 50.0
End
Weapon TestSniperRifle
  PrimaryDamage = 60.0
End
Weapon TestPilotRifle
  PrimaryDamage = 1.0
  DamageType = KILL_PILOT
End
)";

    // A game with the hero, the sniper and the barracks above and the test map, the core opened on it.
    class LayerFlow {
      public:
        explicit LayerFlow(const std::string& name) : gameTemporaryFolder(name), savedTemporaryFolder(name + "-saved") {
            this->folder = this->gameTemporaryFolder.path();
            this->saved = this->savedTemporaryFolder.path();  // never inside the game folder
            writeBig(this->folder / "MapsZH.big", {{"Maps\\Test Map\\Test Map.map", refPack(testMap())}});
            writeBig(this->folder / "INIZH.big",
                     {{"Data\\INI\\Object\\Test.ini", objectsIni},
                      {"Data\\INI\\Default\\Object.ini",
                       "Object DefaultThingTemplate\n  BuildCost = 0\n  BuildTime = 1\n  Scale = 1.0\nEnd\n"},
                      {"Data\\INI\\CommandButton.ini", buttonsIni},
                      {"Data\\INI\\CommandSet.ini", setsIni},
                      {"Data\\INI\\Weapon.ini", weaponsIni},
                      {"Data\\INI\\Armor.ini", "Armor HumanArmor\nEnd\nArmor TankArmor\nEnd\n"}});
            this->dbPath = (this->folder / "store.sqlite").string();
            REQUIRE(end_editor_initialize(this->dbPath.c_str()));
            this->reader.emplace(makeStorage(this->dbPath));
            this->send("game.open\t" + argument(this->folder));
            this->send("map.open\tmaps/test map/test map.map");
            REQUIRE(this->reader->get<MapRow>(1).state == "ready");
        }
        ~LayerFlow() {
            end_editor_shutdown();
        }

        void send(const std::string& command) {
            const std::string result = end_editor_send(command.c_str());
            INFO(command);
            REQUIRE(result.empty());
            this->run();
            INFO(this->reader->get<MapEditorRow>(1).note);
            REQUIRE(this->reader->get<MapEditorRow>(1).noteKind != "error");
        }
        // A command the editor refuses when it runs: its note.
        std::string refusedNote(const std::string& command) {
            end_editor_send(command.c_str());
            this->run();
            const auto editor = this->reader->get<MapEditorRow>(1);
            return editor.noteKind == "error" ? editor.note : std::string();
        }
        void run() {
            while (end_editor_pending_work() > 0) {
                end_editor_update();
            }
        }
        std::optional<ObjectRow> object(const std::string& name) {
            using namespace sqlite_orm;
            auto rows = this->reader->get_all<ObjectRow>(where(c(&ObjectRow::name) == name));
            if (rows.empty()) {
                return std::nullopt;
            }
            REQUIRE(rows.size() == 1);
            return rows.front();
        }
        std::string slot(const std::string& set, int slot) {
            using namespace sqlite_orm;
            for (auto&& button: this->reader->select(
                     &CommandSetSlotRow::button,
                     where(c(&CommandSetSlotRow::setName) == set && c(&CommandSetSlotRow::slot) == slot))) {
                return button;
            }
            return "";
        }
        LayerRow layer() {
            return this->reader->get<LayerRow>(1);
        }

        TemporaryFolder gameTemporaryFolder;
        TemporaryFolder savedTemporaryFolder;
        std::filesystem::path folder;
        std::filesystem::path saved;
        std::string dbPath;
        std::optional<Storage> reader;
    };
}

TEST_CASE("INI text renders back byte for byte and edits change only their lines") {
    const std::string text = "; map objects\r\n"
                             "Object TestHero\r\n"
                             "  BuildCost = 1500   ; was 1000\r\n"
                             "  Body = ActiveBody ModuleTag_02\r\n"
                             "    MaxHealth = 200.0\r\n"
                             "  end\r\n"
                             "END\r\n"
                             "\r\n"
                             "Weather\r\n"
                             "  SnowEnabled = yes\r\n"
                             "End";  // no line end at the end
    auto document = ini::Document::parse(text);
    CHECK(document.render() == text);
    const auto hero = document.findBlock("Object", "TestHero");
    REQUIRE(hero);
    CHECK(document.lines()[*hero].depth == 0);
    CHECK(document.lines()[4].depth == 2);  // MaxHealth inside the Body module
    CHECK(document.blockEnd(*hero) == 6);
    document.setField(*hero, "BuildCost", "3000");
    CHECK(document.lines()[2].text == "  BuildCost = 3000   ; was 1000");  // its comment kept
    document.setField(*hero, "Scale", "2.0");
    CHECK(document.lines()[6].text == "  Scale = 2.0");  // before the object's End
    CHECK(document.lines()[6].end == ini::LineEnd::crlf);  // the file's line end
    const auto weather = document.findBlock("Weather", "");
    REQUIRE(weather);
    const auto rendered = document.render();
    CHECK(rendered.substr(rendered.size() - 22) == "SnowEnabled = yes\r\nEnd");

    SECTION("a block without its End and an End without a block") {
        const auto broken = ini::Document::parse("Object A\n  Side = X\nObject B\nEnd\nEnd\n");
        CHECK(broken.render() == "Object A\n  Side = X\nObject B\nEnd\nEnd\n");
        CHECK(broken.lines()[2].stray);  // B starts while A is open
        CHECK(broken.lines()[2].depth == 0);
        CHECK(broken.lines()[4].stray);  // the last End closes nothing
    }
    SECTION("\"Key = = value\" is read like the game reads it") {
        const auto document = ini::Document::parse("Object A\n  CommandSet = = ASet\nEnd\n");
        CHECK(document.value(1) == "ASet");
    }
}

TEST_CASE("map.str renders back byte for byte") {
    const std::string text =
        "// strings\nMAP:Hero\n\"Red \\\"Hero\\\"\"\nEND\n\nOBJECT:Long\n\"first\n second\"\nEND\n";
    auto strings = MapStrings::parse(text);
    CHECK(strings.render() == text);
    REQUIRE(strings.find("map:hero"));  // labels without case, like the game
    CHECK(*strings.find("MAP:Hero") == "Red \"Hero\"");
    CHECK(*strings.find("OBJECT:Long") == "first  second");  // a line end is a space
    strings.set("MAP:Hero", "Blue");
    strings.set("MAP:New", "Line\nTwo");
    CHECK(strings.render() == "// strings\nMAP:Hero\n\"Blue\"\nEND\n\nOBJECT:Long\n\"first\n "
                              "second\"\nEND\n\nMAP:New\n\"Line\\nTwo\"\nEND\n");
    CHECK(MapStrings::parse(strings.render()).render() == strings.render());
}

TEST_CASE("map.str: the UTF-8 byte order mark is kept, and an ASCII file gets it for other letters") {
    const std::string marked = "\xEF\xBB\xBFMAP:Hero\n\"\xD0\x93\xD0\xB5\xD1\x80\xD0\xBE\xD0\xB9\"\nEND\n";
    auto strings = MapStrings::parse(marked);
    CHECK(strings.isUtf8());
    CHECK(strings.render() == marked);
    REQUIRE(strings.find("MAP:Hero"));  // the mark is not part of the first label
    CHECK(*strings.find("MAP:Hero") == "\xD0\x93\xD0\xB5\xD1\x80\xD0\xBE\xD0\xB9");

    auto ascii = MapStrings::parse("MAP:A\n\"a\"\nEND\n");
    CHECK_FALSE(ascii.isUtf8());
    ascii.set("MAP:B", "b");
    CHECK_FALSE(ascii.isUtf8());
    ascii.set("MAP:C", "\xD0\x96");
    CHECK(ascii.isUtf8());
    CHECK(ascii.render() == "\xEF\xBB\xBFMAP:A\n\"a\"\nEND\n\nMAP:B\n\"b\"\nEND\n\nMAP:C\n\"\xD0\x96\"\nEND\n");

    // A file with Latin-1 bytes stays as it is.
    auto latin1 = MapStrings::parse("MAP:A\n\"\xE9\"\nEND\n");
    latin1.set("MAP:C", "\xD0\x96");
    CHECK_FALSE(latin1.isUtf8());
}

TEST_CASE("Flow: a hero copied for one map, changed, with another unit's ability, built in a barracks") {
    LayerFlow flow("end-editor-layer-flow");
    // No map.ini yet: the game's objects only.
    CHECK(flow.layer().objectCount == 0);
    CHECK(flow.object("TestHero")->layer.empty());
    CHECK(flow.slot("TestBarracksCommandSet", 1) == "Command_ConstructTestHero");

    flow.send("mapobj.copy\tTestHero\tTestHeroRed");
    auto red = flow.object("TestHeroRed");
    REQUIRE(red);
    CHECK(red->layer == "copy");
    CHECK(red->parent == "TestHero");
    CHECK(red->model == "THero");  // it looks like its original
    CHECK(red->buildCost == 1500);
    CHECK(flow.layer().edited);
    CHECK(flow.reader->get<MapRow>(1).edited);  // the map has unsaved changes

    flow.send("mapobj.set\tTestHeroRed\tscale\t2");
    flow.send("mapobj.tint\tTestHeroRed\t1\t0.3\t0.3");
    flow.send("mapobj.set\tTestHeroRed\tbuild_cost\t3000");
    flow.send("mapobj.set\tTestHeroRed\tdisplay_name\tRed Hero");
    flow.send("mapobj.set\tTestHeroRed\tmax_health\t400");
    flow.send("mapobj.set\tTestHeroRed\tarmor\tTankArmor");
    flow.send("mapobj.damage\tTestHeroRed\tPRIMARY\t250");
    flow.send("mapobj.damage\tTestHeroRed\tSECONDARY\t100");
    flow.send("mapobj.ability\tTestHeroRed\tTestSniper\tCommand_TestSnipe");
    flow.send("mapobj.build\tTestBarracks\tTestHeroRed");

    red = flow.object("TestHeroRed");
    CHECK(red->scale == Approx(2));
    CHECK(red->tintG == Approx(0.3));
    CHECK(red->buildCost == 3000);
    CHECK(red->displayText == "Red Hero");
    CHECK(red->maxHealth == Approx(400));
    CHECK(red->armor == "TankArmor");
    CHECK(red->commandSet == "TestHeroRedCommandSet");  // its own, the original keeps its set
    CHECK(flow.slot("TestHeroCommandSet", 3).empty());
    CHECK(flow.slot("TestHeroRedCommandSet", 1) == "Command_TestKnife");
    CHECK(flow.slot("TestHeroRedCommandSet", 3) == "Command_TestSnipe_TERTIARY");  // the first free slot
    CHECK(flow.slot("TestBarracksCommandSet", 2) == "Command_ConstructTestHeroRed");
    CHECK(flow.object("TestBarracks")->layer == "override");  // its command set is the map's
    CHECK(flow.object("TestHero")->layer.empty());  // the original is untouched
    CHECK(flow.object("TestHero")->buildCost == 1500);
    {
        using namespace sqlite_orm;
        const auto weapons = flow.reader->get_all<LayerWeaponRow>(where(c(&LayerWeaponRow::object) == "TestHeroRed"),
                                                                  order_by(&LayerWeaponRow::id));
        REQUIRE(weapons.size() == 3);
        CHECK(weapons[0].weapon == "TestRifle_TestHeroRed");
        CHECK(weapons[0].damage == Approx(250));
        CHECK(weapons[0].mapWeapon);
        CHECK(weapons[2].slot == "TERTIARY");
        CHECK(weapons[2].weapon == "TestPilotRifle");  // the sniper's vehicle snipe, not copied
        const auto snipe =
            flow.reader->get_all<CommandButtonRow>(where(c(&CommandButtonRow::name) == "Command_TestSnipe_TERTIARY"));
        REQUIRE(snipe.size() == 1);
        CHECK(snipe[0].weaponSlot == "TERTIARY");
        CHECK(snipe[0].layer == "map");
    }
    CHECK(flow.layer().errorCount == 0);

    // What the game reads: blocks before what needs them, the reskin before every Object block.
    const auto ini = flow.layer().iniText;

    INFO(ini);
    const auto weapon = ini.find("Weapon TestRifle_TestHeroRed"),
               reskin = ini.find("ObjectReskin TestHeroRed TestHero"), object = ini.find("Object TestHeroRed"),
               button = ini.find("CommandButton Command_ConstructTestHeroRed"),
               set = ini.find("CommandSet TestBarracksCommandSet");
    REQUIRE(weapon != std::string::npos);
    REQUIRE(reskin != std::string::npos);
    CHECK(weapon < reskin);
    CHECK(reskin < object);
    CHECK(object < button);
    CHECK(button < set);
    CHECK(contains(ini, "  Scale = 2.0\n"));
    CHECK(contains(ini, "  ColorTint = R:1.0 G:0.3 B:0.3\n"));
    CHECK(contains(ini, "  BuildCost = 3000\n"));
    CHECK(contains(ini, "  DisplayName = MAP:TestHeroRed\n"));
    CHECK(contains(ini,
                   "  ReplaceModule ModuleTag_02\n    Body = ActiveBody ModuleTag_02_Map\n      MaxHealth = 400.0\n"));
    CHECK(contains(ini, "    Weapon = PRIMARY TestRifle_TestHeroRed\n"));
    CHECK(contains(ini, "    Weapon = TERTIARY TestPilotRifle\n"));
    CHECK(contains(ini, "    AutoChooseSources = TERTIARY NONE\n"));
    CHECK(contains(ini, "  PrimaryDamage = 250.0   ; per shot\n"));  // the copy keeps the comment
    CHECK(contains(ini,
                   "CommandSet TestBarracksCommandSet\n  2 = Command_ConstructTestHeroRed\nEnd\n"));  // only the change
    CHECK(contains(flow.layer().stringsText, "MAP:TestHeroRed\n\"Red Hero\"\nEND\n"));

    // Placed on the map: drawn scaled and tinted.
    flow.send("map.place\tTestHeroRed\t20\t20\t0\tteamPlyrRed");
    const auto placed = flow.reader->get<MapRow>(1).lastObject;
    const auto row = flow.reader->get<MapObjectRow>(placed);
    CHECK(row.templateName == "TestHeroRed");
    CHECK(row.scale == Approx(2));
    CHECK(row.tintB == Approx(0.3));

    // Saved: map.ini and map.str inside the END map; opened again, the same layer.
    const auto mapFile = flow.saved / "Red" / "Red.endmap";
    flow.send("map.save\t" + argument(mapFile));
    const auto content = endMapContent(mapFile);
    REQUIRE(content.mapIni.size() == 1);
    CHECK(std::string(content.mapIni.at(0).text.begin(), content.mapIni.at(0).text.end()) == ini);
    CHECK(std::any_of(content.mapStrings.begin(), content.mapStrings.end(), [](const auto& mapString) {
        return mapString.text == "Red Hero";
    }));
    CHECK_FALSE(flow.layer().edited);
    flow.send("map.open\t" + argument(mapFile));
    CHECK(flow.layer().iniText == ini);
    CHECK(flow.object("TestHeroRed")->buildCost == 3000);
    CHECK(flow.object("TestHeroRed")->layer == "copy");

    // Another map: the copy is gone, the game's objects are back.
    flow.send("map.open\tmaps/test map/test map.map");
    CHECK_FALSE(flow.object("TestHeroRed"));
    CHECK(flow.object("TestBarracks")->layer.empty());
    CHECK(flow.slot("TestBarracksCommandSet", 2).empty());
}

TEST_CASE("Flow: an object's button image and portrait drawn from its models (mapobj.cameo)") {
    LayerFlow flow("end-editor-layer-cameo");
    flow.send("mapobj.copy\tTestHero\tTestHeroRed");
    flow.send("mapobj.build\tTestBarracks\tTestHeroRed");
    flow.send("mapobj.cameo\tTestHeroRed\t40\t20\t1.5\tGround");
    const auto ini = flow.layer().iniText;
    INFO(ini);
    CHECK(flow.layer().errorCount == 0);
    CHECK(contains(ini,
                   "ModelCameo TestHeroRedButton\n  Model = THero\n  Size = X:60 Y:48\n  Yaw = 40.0\n  Pitch = 20.0\n"
                   "  Zoom = 1.5\n  Background = Ground\nEnd\n"));
    CHECK(contains(ini, "ModelCameo TestHeroRedPortrait\n  Model = THero\n  Size = X:120 Y:96\n"));
    CHECK(contains(ini, "  ButtonImage = TestHeroRedButton\n"));
    CHECK(contains(ini, "  SelectPortrait = TestHeroRedPortrait\n"));
    // The images come before the object and the build button that name them (the game looks them up when it reads).
    const auto cameo = ini.find("ModelCameo TestHeroRedButton");
    const auto object = ini.find("Object TestHeroRed");
    const auto button = ini.find("CommandButton Command_ConstructTestHeroRed");
    REQUIRE(button != std::string::npos);
    CHECK(cameo < object);
    CHECK(cameo < button);
    CHECK(ini.find("  ButtonImage = TestHeroRedButton\n", button) != std::string::npos);

    // Again with other numbers: the blocks are replaced, not added.
    flow.send("mapobj.cameo\tTestHeroRed");
    const auto again = flow.layer().iniText;
    CHECK(again.find("ModelCameo TestHeroRedButton") == again.rfind("ModelCameo TestHeroRedButton"));
    CHECK(contains(again, "  Yaw = 30.0\n  Pitch = 25.0\n  Zoom = 1.0\n  Background = Water\n"));

    CHECK(contains(flow.refusedNote("mapobj.cameo\tNoSuchObject"), "No object NoSuchObject"));
    CHECK(std::string(end_editor_send("mapobj.cameo\tTestHeroRed\t30\t25\t0")) == "error:bad_argument");
    CHECK(std::string(end_editor_send("mapobj.cameo\tTestHeroRed\t30\t25\t1\tLava")) == "error:bad_argument");
}

TEST_CASE("Flow: delete a copy, revert a game object, refusals") {
    LayerFlow flow("end-editor-layer-delete");
    flow.send("mapobj.copy\tTestHero\tTestHeroRed");
    flow.send("mapobj.set\tTestHeroRed\tdisplay_name\tRed Hero");
    flow.send("mapobj.damage\tTestHeroRed\tPRIMARY\t250");
    flow.send("mapobj.build\tTestBarracks\tTestHeroRed");
    flow.send("map.place\tTestHeroRed\t20\t20\t0\tteamPlyrRed");
    const auto placed = flow.reader->get<MapRow>(1).lastObject;

    CHECK(contains(flow.refusedNote("mapobj.delete\tTestHeroRed"), "1 objects on the map are TestHeroRed"));
    flow.send("map.delete\t" + std::to_string(placed));
    flow.send("mapobj.delete\tTestHeroRed");
    // Everything made for it went with it.
    CHECK(flow.layer().iniText.empty());
    CHECK(flow.layer().stringsText.empty());
    CHECK_FALSE(flow.object("TestHeroRed"));
    CHECK(flow.object("TestBarracks")->layer.empty());

    flow.send("mapobj.override\tTestSniper");
    flow.send("mapobj.set\tTestSniper\tbuild_time\t5");
    CHECK(flow.object("TestSniper")->layer == "override");
    CHECK(flow.object("TestSniper")->buildTime == Approx(5));
    CHECK(flow.layer().iniText == "Object TestSniper\n  BuildTime = 5.0\nEnd\n");
    flow.send("mapobj.revert\tTestSniper");
    CHECK(flow.object("TestSniper")->layer.empty());
    CHECK(flow.layer().iniText.empty());

    CHECK(contains(flow.refusedNote("mapobj.copy\tTestHero\tTestSniper"), "already"));
    CHECK(contains(flow.refusedNote("mapobj.copy\tTestHero\tBad Name"), "letters"));
    CHECK(contains(flow.refusedNote("mapobj.copy\tNoSuchThing\tX"), "No object"));
    CHECK(contains(flow.refusedNote("mapobj.set\tTestHero\tarmor\tPaperArmor"), "No Armor"));
    CHECK(contains(flow.refusedNote("mapobj.delete\tTestHero"), "not an object of this map"));
    CHECK(std::string(end_editor_send("mapobj.button\tTestHero\t19\tCommand_Stop")) == "error:bad_argument");
    CHECK(std::string(end_editor_send("mapobj.set\tTestHero\tscale\t-1")) == "error:bad_argument");
    CHECK(std::string(end_editor_send("mapobj.damage\tTestHero\tFOURTH\t1")) == "error:bad_argument");
    flow.run();

    // A game set can change a slot but not empty one the game fills: the object gets a set of its own.
    flow.send("mapobj.button\tTestBarracks\t1\t");
    CHECK(flow.object("TestBarracks")->commandSet == "TestBarracksCommandSet_Map");
    CHECK(flow.slot("TestBarracksCommandSet_Map", 1).empty());
    CHECK(flow.slot("TestBarracksCommandSet_Map", 14) == "Command_Sell");
    CHECK(flow.slot("TestBarracksCommandSet", 1) == "Command_ConstructTestHero");
    flow.send("mapobj.swap\tTestBarracks\t1\t14");
    CHECK(flow.slot("TestBarracksCommandSet_Map", 1) == "Command_Sell");
}

TEST_CASE("Notes: what the game would refuse in a map.ini") {
    LayerFlow flow("end-editor-layer-notes");
    // An EA map in a folder of its own, with a map.ini written by hand.
    const auto mapFolder = flow.saved / "Noted";
    std::filesystem::create_directories(mapFolder);
    std::ofstream(mapFolder / "Noted.map", std::ios::binary) << testMap();
    std::ofstream(mapFolder / "map.ini", std::ios::binary)
        << "Object TestHero\n  Body = ActiveBody ModuleTag_09\n  End\nEnd\n"
           "ObjectReskin Ghost NoSuchObject\nEnd\n"
           "CommandSet TestHeroCommandSet\n  16 = Command_Stop\n  5 = Command_Nothing\nEnd\n"
           "Wether\nEnd\n"
           "End\n";
    flow.send("map.open\t" + argument(mapFolder / "Noted.map"));
    std::vector<std::string> notes;
    for (const auto& note: flow.reader->get_all<LayerNoteRow>()) {
        notes.push_back(note.level + ": " + note.text);
    }
    const auto has = [&](const std::string& part) {
        return std::any_of(notes.begin(), notes.end(), [&](const std::string& note) {
            return contains(note, part);
        });
    };
    INFO(notes.size());
    CHECK(has("error: TestHero: the module on line 2 is not inside AddModule"));
    CHECK(has("error: ObjectReskin Ghost (line 5): there is no object NoSuchObject"));
    CHECK(has("no CommandButton Command_Nothing"));
    CHECK(has("warning: TestHero: slot 16 (Command_Stop) is not shown"));
    CHECK(has("\"Wether\" is not a block the game knows"));
    CHECK(has("End without a block"));
    CHECK(flow.layer().errorCount >= 5);
    // Opened and saved unchanged (as an END map), the file is as it was.
    const auto before = readFile(mapFolder / "map.ini");
    flow.send("map.save\t" + argument(mapFolder / "Noted.endmap"));
    const auto content = endMapContent(mapFolder / "Noted.endmap");
    REQUIRE(content.mapIni.size() == 1);
    CHECK(std::string(content.mapIni.at(0).text.begin(), content.mapIni.at(0).text.end()) == before);
    CHECK(readFile(mapFolder / "map.ini") == before);
}

// END @feature fnc12 17/12/2026 A map with its own animation clip (art/w3d) and an ExtendModule in its map.ini.
TEST_CASE("Map animation clips: kept from the map's folder into the END map, and through open and save again") {
    LayerFlow flow("end-editor-layer-clips");
    const auto mapFolder = flow.saved / "Clipped";
    std::filesystem::create_directories(mapFolder / "art" / "w3d");
    std::ofstream(mapFolder / "Clipped.map", std::ios::binary) << testMap();
    const std::string mapIni = "Object TestHero\n"
                               "  ExtendModule ModuleTag_01\n"
                               "    ConditionState = USER_2\n"
                               "      Model = TestHero_SKN\n"
                               "      Animation = TestHero_SKL.EndProne\n"
                               "    End\n"
                               "  End\n"
                               "End\n";
    std::ofstream(mapFolder / "map.ini", std::ios::binary) << mapIni;
    const std::string clip = container(0x200,
                                       {animationHeader("ENDPRONE", "TESTHERO_SKL", 2, false),
                                        rawChannel(6, 1, 0, 1, 4, {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f})});
    std::ofstream(mapFolder / "art" / "w3d" / "endprone.w3d", std::ios::binary) << clip;
    flow.send("map.open\t" + argument(mapFolder / "Clipped.map"));
    for (const auto& note: flow.reader->get_all<LayerNoteRow>()) {
        INFO(note.level + ": " + note.text);
        CHECK(note.level != "error");
    }

    const auto clipRow = [&](const std::filesystem::path& endMap) {
        const auto content = endMapContent(endMap);
        for (const auto& mapFileRow: content.mapFiles) {
            if (mapFileRow.name == "art/w3d/endprone.w3d") {
                return std::string(mapFileRow.bytes.begin(), mapFileRow.bytes.end());
            }
        }
        return std::string();
    };
    flow.send("map.save\t" + argument(mapFolder / "Clipped.endmap"));
    CHECK(clipRow(mapFolder / "Clipped.endmap") == clip);
    const auto content = endMapContent(mapFolder / "Clipped.endmap");
    REQUIRE(content.mapIni.size() == 1);
    CHECK(std::string(content.mapIni.at(0).text.begin(), content.mapIni.at(0).text.end()) == mapIni);

    // The END map opened (no folder next to it now) and saved again elsewhere: the clip is still in it.
    std::filesystem::remove_all(mapFolder / "art");
    flow.send("map.open\t" + argument(mapFolder / "Clipped.endmap"));
    flow.send("map.save\t" + argument(flow.saved / "Again.endmap"));
    CHECK(clipRow(flow.saved / "Again.endmap") == clip);
}

TEST_CASE("Undo and redo: map object edits and placed objects in one history, the exact text") {
    LayerFlow flow("end-editor-layer-undo");
    const auto state = [&] {
        const auto layer = flow.layer();
        return std::pair{layer.iniText, layer.stringsText};
    };
    const auto map = [&] {
        return flow.reader->get<MapRow>(1);
    };
    const auto note = [&] {
        return flow.reader->get<MapEditorRow>(1).note;
    };
    const auto objectCount = map().objectCount;
    std::vector<std::pair<std::string, std::string>> texts{state()};
    flow.send("mapobj.copy\tTestHero\tTestHeroRed");
    texts.push_back(state());
    flow.send("mapobj.set\tTestHeroRed\tdisplay_name\tRed Hero");
    texts.push_back(state());
    flow.send("mapobj.set\tTestHeroRed\tscale\t2");
    texts.push_back(state());
    flow.send("map.place\tTestHeroRed\t20\t20\t0\tteamPlyrRed");  // a placed object: the same history
    const auto placed = map().lastObject;
    flow.send("mapobj.tint\tTestHeroRed\t1\t0.3\t0.3");
    texts.push_back(state());
    flow.send("mapobj.ability\tTestHeroRed\tTestSniper\tCommand_TestSnipe");
    texts.push_back(state());
    flow.send("mapobj.build\tTestBarracks\tTestHeroRed");
    texts.push_back(state());
    CHECK(map().undoCount == 7);
    // A field set to what it is, a button that is there already, a refused edit: no step.
    flow.send("mapobj.set\tTestHeroRed\tscale\t2");
    flow.send("mapobj.build\tTestBarracks\tTestHeroRed");
    flow.refusedNote("mapobj.set\tTestHeroRed\tarmor\tPaperArmor");
    CHECK(map().undoCount == 7);

    flow.send("map.undo");
    CHECK(note() == "Undone: TestBarracks builds TestHeroRed");
    CHECK(state() == texts[5]);
    CHECK(flow.slot("TestBarracksCommandSet", 2).empty());
    CHECK(flow.object("TestBarracks")->layer.empty());
    flow.send("map.undo");
    CHECK(state() == texts[4]);
    CHECK(flow.slot("TestHeroRedCommandSet", 3).empty());
    flow.send("map.undo");
    CHECK(state() == texts[3]);
    CHECK(flow.object("TestHeroRed")->tintG == Approx(1));
    CHECK(flow.reader->get<MapObjectRow>(placed).tintG == Approx(1));  // the placed one drawn untinted
    flow.send("map.undo");  // the placement
    CHECK(state() == texts[3]);
    CHECK(map().objectCount == objectCount);
    flow.send("map.undo");
    CHECK(note() == "Undone: TestHeroRed: scale 2.0");
    CHECK(state() == texts[2]);
    CHECK(flow.object("TestHeroRed")->scale == Approx(1));
    flow.send("map.undo");
    CHECK(state() == texts[1]);
    CHECK(flow.object("TestHeroRed")->displayText != "Red Hero");
    flow.send("map.undo");
    CHECK(state() == texts[0]);
    CHECK_FALSE(flow.object("TestHeroRed"));
    CHECK_FALSE(map().edited);  // back to the map as it was opened
    CHECK_FALSE(flow.layer().edited);
    CHECK(map().redoCount == 7);
    flow.send("map.undo");
    CHECK(note() == "Nothing to undo");

    for (int step = 1; step <= 7; ++step) {
        flow.send("map.redo");
    }
    CHECK(state() == texts[6]);
    CHECK(map().objectCount == objectCount + 1);
    CHECK(flow.reader->get<MapObjectRow>(placed).scale == Approx(2));
    CHECK(flow.reader->get<MapObjectRow>(placed).tintG == Approx(0.3));
    CHECK(flow.slot("TestBarracksCommandSet", 2) == "Command_ConstructTestHeroRed");
    CHECK(note() == "Redone: TestBarracks builds TestHeroRed");

    // Saved, undone, saved again: the files are what that step had, byte for byte.
    const auto mapFile = flow.saved / "Undo" / "Undo.endmap";
    flow.send("map.save\t" + argument(mapFile));
    CHECK_FALSE(map().edited);
    flow.send("map.undo");
    flow.send("map.undo");
    CHECK(map().edited);
    CHECK(flow.layer().edited);
    flow.send("map.save\t" + argument(mapFile));
    const auto content = endMapContent(mapFile);
    REQUIRE(content.mapIni.size() == 1);
    CHECK(std::string(content.mapIni.at(0).text.begin(), content.mapIni.at(0).text.end()) == texts[4].first);
    REQUIRE_FALSE(content.mapStrings.empty());
    for (const auto& mapString: content.mapStrings) {
        CHECK(contains(texts[4].second, mapString.label + "\n\"" + mapString.text + "\"\nEND"));
    }

    // A new edit drops what could be redone.
    flow.send("mapobj.set\tTestHeroRed\tbuild_cost\t3000");
    CHECK(map().redoCount == 0);
    flow.send("map.redo");
    CHECK(note() == "Nothing to redo");

    // A delete undone: the copy is back with everything it had.
    flow.send("map.delete\t" + std::to_string(placed));
    flow.send("mapobj.delete\tTestHeroRed");
    CHECK_FALSE(flow.object("TestHeroRed"));
    flow.send("map.undo");
    CHECK(flow.object("TestHeroRed")->buildCost == 3000);
    CHECK(flow.object("TestHeroRed")->displayText == "Red Hero");
    CHECK(flow.object("TestHeroRed")->scale == Approx(2));

    // A map with a map.ini of its own (written by hand, CRLF, a comment): edited and undone, the
    // text is the file's again, byte for byte.
    const auto folder = flow.saved / "Handmade";
    std::filesystem::create_directories(folder);
    std::ofstream(folder / "Handmade.map", std::ios::binary) << testMap();
    const std::string handmade = "; by hand\r\nObject TestSniper\r\n  BuildCost = 700   ; cheap\r\nEnd\r\n";
    std::ofstream(folder / "map.ini", std::ios::binary) << handmade;
    flow.send("map.open\t" + argument(folder / "Handmade.map"));
    REQUIRE(flow.layer().iniText == handmade);
    flow.send("mapobj.set\tTestSniper\tbuild_cost\t900");
    flow.send("mapobj.set\tTestSniper\tscale\t1.5");
    flow.send("mapobj.build\tTestBarracks\tTestSniper");
    CHECK(flow.layer().iniText != handmade);
    flow.send("map.undo");
    flow.send("map.undo");
    flow.send("map.undo");
    CHECK(flow.layer().iniText == handmade);
    CHECK(flow.object("TestSniper")->buildCost == 700);
    CHECK_FALSE(map().edited);
    flow.send("map.redo");
    CHECK(contains(flow.layer().iniText, "  BuildCost = 900   ; cheap\r\n"));
}

TEST_CASE(
    "The command set's +: a unit, an ability, any button into the next free slot; what the map changes (purple)") {
    LayerFlow flow("end-editor-layer-plus");
    // The game's objects: nothing of the map.
    CHECK(flow.object("TestBarracks")->mapChanged.empty());
    CHECK(flow.object("TestBarracks")->changedSlots.empty());

    flow.send("mapobj.copy\tTestHero\tTestHeroRed");
    CHECK(flow.object("TestHeroRed")->mapChanged.empty());  // a copy, nothing changed yet
    // + Build Unit on the barracks (a game object): the next free slot, 2.
    flow.send("mapobj.train\tTestBarracks\tTestHeroRed");
    CHECK(flow.slot("TestBarracksCommandSet", 2) == "Command_ConstructTestHeroRed");
    CHECK(flow.reader->get<MapEditorRow>(1).note == "TestBarracks builds TestHeroRed");
    CHECK(flow.object("TestBarracks")->mapChanged == "command_set");
    CHECK(flow.object("TestBarracks")->changedSlots == "2");  // slot 1 is the game's
    const auto trained = flow.layer().iniText;
    CHECK(contains(flow.refusedNote("mapobj.train\tTestBarracks\tTestHeroRed"), "builds TestHeroRed already (slot 2)"));
    CHECK(contains(flow.refusedNote("mapobj.train\tTestBarracks\tTestHero"), "already (slot 1)"));
    CHECK(flow.layer().iniText == trained);

    // + Ability from another object (slot 0: the next free one) and + any button.
    flow.send("mapobj.ability\tTestHeroRed\tTestSniper\tCommand_TestSnipe");
    CHECK(flow.slot("TestHeroRedCommandSet", 3) == "Command_TestSnipe_TERTIARY");
    flow.send("mapobj.add\tTestHeroRed\tCommand_Sell");
    CHECK(flow.slot("TestHeroRedCommandSet", 4) == "Command_Sell");
    CHECK(contains(flow.refusedNote("mapobj.add\tTestHeroRed\tCommand_Sell"), "has Command_Sell already (slot 4)"));
    CHECK(contains(flow.refusedNote("mapobj.add\tTestHeroRed\tCommand_Nothing"), "No CommandButton Command_Nothing"));
    flow.send("mapobj.set\tTestHeroRed\tscale\t2");
    flow.send("mapobj.set\tTestHeroRed\tbuild_cost\t3000");
    CHECK(flow.object("TestHeroRed")->mapChanged == "scale build_cost command_set");
    CHECK(flow.object("TestHeroRed")->changedSlots == "3 4");
    flow.send("mapobj.set\tTestHeroRed\tbuild_cost\t1500");  // its original's again: not purple
    CHECK(flow.object("TestHeroRed")->mapChanged == "scale command_set");

    // Full: 14 shown slots taken, + refused, nothing changed and no undo step.
    for (int slot = 5; slot <= 13; ++slot) {
        flow.send("mapobj.button\tTestHeroRed\t" + std::to_string(slot) + "\tCommand_TestKnife");
    }
    const auto full = flow.layer().iniText;
    const auto steps = flow.reader->get<MapRow>(1).undoCount;
    CHECK(contains(flow.refusedNote("mapobj.add\tTestHeroRed\tCommand_TestCharge"),
                   "TestHeroRed has no free button: all 14 slots of its command set are taken"));
    CHECK(contains(flow.refusedNote("mapobj.train\tTestHeroRed\tTestSniper"), "no free button"));
    CHECK(flow.layer().iniText == full);
    CHECK(flow.reader->get<MapRow>(1).undoCount == steps);

    // Undone back to the game's: nothing purple.
    for (auto step = steps; step > 0; --step) {
        flow.send("map.undo");
    }
    CHECK(flow.object("TestBarracks")->mapChanged.empty());
    CHECK_FALSE(flow.object("TestHeroRed"));
    CHECK(std::string(end_editor_send("mapobj.add\tTestBarracks")) == "error:missing_argument");
}
