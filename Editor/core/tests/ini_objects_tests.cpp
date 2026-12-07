#include "ini_objects.h"

#include <catch2/catch_test_macros.hpp>

using namespace end_editor;

namespace {
    // Written in the style of the game's object INI files (made up, not copied).
    constexpr const char* sampleIni = R"(
;------------------------------------------------------------------------------
Object TestBoat
  ; *** ART Parameters ***
  Draw = W3DModelDraw ModuleTag_01
    ConditionState = DAMAGED
      Model = TBoat_D
    End
    DefaultConditionState
      Model = TBoat   ; the healthy model
      Turret = TurretBone
      Animation = TBoat.TBoat
      WeaponMuzzleFlash = PRIMARY GunFX
      WeaponMuzzleFlash = SECONDARY RocketFX
      HideSubObject = Sail Flag01
    End
    ConditionState = REALLYDAMAGED
      HideSubObject = Mast   ; only when damaged
    End
  End
  Draw = W3DModelDraw ModuleTag_Wake
    DefaultConditionState
      Model = TBoatWake
      HideSubObject = NotThisOne
    End
  End
  DisplayName      = OBJECT:TestBoat
  Side             = Civilian
  EditorSorting    = VEHICLE
  Buildable        = No
  KindOf           = PRELOAD SELECTABLE VEHICLE   // comment in C++ style
  ArmorSet
    Conditions = None
    Armor      = BoatArmor
  End
  Behavior = AIUpdateInterface ModuleTag_02
    Turret
      TurretTurnRate = 60
    End
  End
  Body = ActiveBody ModuleTag_03
    MaxHealth = 100
  End
  UnitSpecificSounds
    VoiceMove = NoSound
  End
End

ObjectReskin TestBoatRed TestBoat
  Draw = W3DModelDraw ModuleTag_01
    DefaultConditionState
      Model = TBoatRed
    End
  End
End

ChildObject TestBoatChild TestBoatRed
  Side = America
End

Object TestTree
  Draw = W3DTreeDraw ModuleTag_01
    ModelName = TTree01
    TextureName = TTree01.tga
  End
End
)";
}

TEST_CASE("Object blocks and their fields") {
    const auto result = parseObjects(sampleIni, "data/ini/object/test.ini");
    INFO((result.warnings.empty() ? std::string() : result.warnings.front()));
    REQUIRE(result.warnings.empty());
    REQUIRE(result.objects.size() == 4);

    const auto& boat = result.objects[0];
    CHECK(boat.name == "TestBoat");
    CHECK(boat.definition == "Object");
    CHECK(boat.parent.empty());
    CHECK(boat.side == "Civilian");
    CHECK(boat.kindOf == "PRELOAD SELECTABLE VEHICLE");
    CHECK(boat.buildable == "No");
    CHECK(boat.editorSorting == "VEHICLE");
    CHECK(boat.displayName == "OBJECT:TestBoat");
    CHECK(boat.model == "TBoat");  // default state wins over the damaged one listed first
    CHECK(boat.muzzleFlashes == "GunFX RocketFX");
    CHECK(boat.hiddenSubObjects == "Sail Flag01");  // the second Draw module is not read
    CHECK(boat.sourceFile == "data/ini/object/test.ini");
    CHECK(boat.line == 3);

    CHECK(result.objects[1].definition == "ObjectReskin");
    CHECK(result.objects[1].parent == "TestBoat");
    CHECK(result.objects[1].model == "TBoatRed");
    CHECK(result.objects[2].parent == "TestBoatRed");
    CHECK(result.objects[3].model == "TTree01");  // W3DTreeDraw's ModelName
}

TEST_CASE("Reskins and child objects inherit missing fields") {
    auto objects = parseObjects(sampleIni, "test.ini").objects;
    resolveInheritance(objects);
    const auto& red = objects[1];
    CHECK(red.side == "Civilian");
    CHECK(red.model == "TBoatRed");  // its own model is kept
    const auto& child = objects[2];
    CHECK(child.side == "America");  // its own side is kept
    CHECK(child.model == "TBoatRed");  // from the parent
    CHECK(child.muzzleFlashes == "GunFX RocketFX");  // from the grandparent
    CHECK(child.kindOf == "PRELOAD SELECTABLE VEHICLE");  // from the grandparent
}

TEST_CASE("Broken INI gives warnings, not a crash") {
    SECTION("unclosed object") {
        const auto result = parseObjects("Object A\n  Side = X\n", "a.ini");
        CHECK(result.objects.empty());
        REQUIRE(result.warnings.size() == 1);
        CHECK(result.warnings[0].find("ends inside object A") != std::string::npos);
    }
    SECTION("text outside an object") {
        const auto result = parseObjects("Weapon W\nEnd\nObject B\nEnd\n", "b.ini");
        CHECK(result.objects.size() == 1);
        CHECK(result.warnings.size() == 1);  // the Weapon block, once
    }
    SECTION("reskin cycle") {
        std::vector<ObjectInfo> objects(2);
        objects[0].name = "A";
        objects[0].parent = "B";
        objects[1].name = "B";
        objects[1].parent = "A";
        resolveInheritance(objects);  // must return
        CHECK(objects[0].side.empty());
    }
}

TEST_CASE("Draw modules with an Offset are pieces of the object's look") {
    // A map.ini object made of several models (END's W3DModelDraw Offset, END-SHIPYARD-DESIGN.md): made-up names.
    constexpr const char* yardIni = R"(
Object TestYard
  AddModule
    Draw = W3DModelDraw ModuleTag_Hall
      ConditionState = NONE
        Model = THall
      End
    End
  End
  AddModule
    Draw = W3DModelDraw ModuleTag_Pier
      Offset = X:-120.0 Y:50 Z:-6
      DefaultConditionState
        Model = TPier
        HideSubObject = Rope
      End
      ConditionState = RUBBLE
        Model = TPier_D
      End
    End
  End
  AddModule
    Draw = W3DModelDraw ModuleTag_Beacon
      Offset = X: -260  Y:0.5  Z:-8
      DefaultConditionState
        Model = TBeacon
      End
    End
  End
  AddModule
    Draw = W3DModelDraw ModuleTag_Extra   ; no Offset: not read, like a tread or upgrade draw
      DefaultConditionState
        Model = TExtra
      End
    End
  End
End

ObjectReskin TestYardRed TestYard
End
)";
    auto objects = parseObjects(yardIni, "map.ini").objects;
    REQUIRE(objects.size() == 2);
    const auto& yard = objects[0];
    CHECK(yard.model == "THall");
    CHECK(yard.modelOffset == std::array<float, 3>{0, 0, 0});
    REQUIRE(yard.pieces.size() == 2);
    CHECK(yard.pieces[0] == ModelPiece{"TPier", "Rope", {-120, 50, -6}});
    CHECK(yard.pieces[1] == ModelPiece{"TBeacon", "", {-260, 0.5f, -8}});
    resolveInheritance(objects);
    CHECK(objects[1].pieces == yard.pieces);  // a reskin keeps them

    // A map's block over a copied object (an override) that adds a Draw module with AddModule: the copied model stays
    // and the added one is a piece, with its ModelScale (the ships' house colour flag, END-SHIPYARD-DESIGN.md 12); a
    // replaced Draw module (ReplaceModule) still replaces the copied model.
    ObjectInfo ship;
    ship.model = "TBoat";
    ObjectFieldReader shipReader(ship, true);
    ini::forEachLine("Object TestShip\n"
                     "  AddModule\n"
                     "    Draw = W3DModelDraw ModuleTag_Flag\n"
                     "      OkToChangeModelColor = Yes\n"
                     "      Offset = X:-30 Y:0 Z:8\n"
                     "      ModelScale = 1.3\n"
                     "      DefaultConditionState\n"
                     "        Model = TFlag\n"
                     "      End\n"
                     "    End\n"
                     "  End\n"
                     "End\n",
                     [&](const ini::LineView& line) {
                         shipReader.line(line);
                     });
    CHECK(ship.model == "TBoat");
    REQUIRE(ship.pieces.size() == 1);
    CHECK(ship.pieces[0] == ModelPiece{"TFlag", "", {-30, 0, 8}, 1.3f});
    ObjectInfo replaced;
    replaced.model = "TBoat";
    ObjectFieldReader replacedReader(replaced, true);
    ini::forEachLine("Object TestShip\n"
                     "  ReplaceModule ModuleTag_01\n"
                     "    Draw = W3DModelDraw ModuleTag_01_Map\n"
                     "      DefaultConditionState\n"
                     "        Model = TOther\n"
                     "      End\n"
                     "    End\n"
                     "  End\n"
                     "End\n",
                     [&](const ini::LineView& line) {
                         replacedReader.line(line);
                     });
    CHECK(replaced.model == "TOther");
    CHECK(replaced.pieces.empty());

    CHECK(parseCoordinates("X:1 Y:2 Z:3") == std::array<float, 3>{1, 2, 3});
    CHECK_FALSE(parseCoordinates("X:1 Y:2"));
    CHECK_FALSE(parseCoordinates("Y:1 X:2 Z:3"));
    CHECK_FALSE(parseCoordinates("X:a Y:2 Z:3"));
}
